#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright 2026 Will Miles

"""Measures the code ntd's containers compile to, beside hand-written equivalents.

Each file in cases/ is named <group>_<impl>.cpp and defines operations in `#if CG_IS(name)` blocks.  Files of a
group define operations of the same names, so each ntd operation sits beside its baseline.  Every
operation is compiled alone, so its size includes whatever helpers it needs, inlined or not.

The compilers are pinned and fetched into a cache, because platforms that share package names
overwrite each other's in ~/.platformio.  Each target compiles with its platform's own flags,
taken from a verbose pio build.

    tools/codegen/codegen.py                     # every target, report to stdout
    tools/codegen/codegen.py -t esp32-a3 -g list
    tools/codegen/codegen.py --json new.json --compare old.json
    tools/codegen/codegen.py --ref 98cfc35       # adds ntd as of that revision
    tools/codegen/codegen.py --asm out/          # keeps each object's disassembly

docs/codegen.md explains the results, and how to add cases and targets.
"""

import argparse
import concurrent.futures
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CASES = os.path.join(HERE, 'cases')
CACHE = os.path.join(os.environ.get('XDG_CACHE_HOME', os.path.expanduser('~/.cache')), 'ntd-codegen')

CTNG = 'https://github.com/espressif/crosstool-NG/releases/download/'
PQT = 'https://github.com/earlephilhower/pico-quick-toolchain/releases/download/5.0.0/'

# name: (an archive's URL and SHA-256), or a PlatformIO registry package, which only pio may
# download.  The Espressif archives are the ones pioarduino's platforms install.
TOOLCHAINS = {
  'xtensa-esp-8.4': 'pio:espressif/toolchain-xtensa-esp32@8.4.0+2021r2-patch5',
  'xtensa-esp-14.4': (CTNG + 'esp-14.4.0_20261030/xtensa-esp-elf-14.4.0_20261030-x86_64-linux-gnu.tar.xz', 'affc6bad2249c80bf08d524af49d81bcc0fb49f0f47fccd6c7283af6d99a7e0a'),
  'xtensa-esp-15.2': (CTNG + 'esp-15.2.0_20251204/xtensa-esp-elf-15.2.0_20251204-x86_64-linux-gnu.tar.xz', '3d50f5cd5f173acfd524e07c1cd69bc99585731a415ca2e5bce879997fe602b8'),
  'riscv-esp-14.4': (CTNG + 'esp-14.4.0_20261030/riscv32-esp-elf-14.4.0_20261030-x86_64-linux-gnu.tar.xz', '08ca85d4128795628317e264cb7771cb4191e04b2e374c84b196953e0b31986f'),
  'riscv-esp-15.2': (CTNG + 'esp-15.2.0_20251204/riscv32-esp-elf-15.2.0_20251204-x86_64-linux-gnu.tar.xz', 'ace5aae6afe98f754947be043d40173e2e22ace57754b11a394b7238eefa01cf'),
  'xtensa-lx106-10.3': 'pio:platformio/toolchain-xtensa@2.100300.220621',
  'arm-pico-16.1': (PQT + 'x86_64-linux-gnu.arm-none-eabi-78c24be.260719.tar.gz', 'c61d50abd186f5e222fb6003ac1c3d657f4716a408d2efe4316020709714ff68'),
  'riscv-pico-16.1': (PQT + 'x86_64-linux-gnu.riscv32-unknown-elf-78c24be.260719.tar.gz', 'efa35f24e7e86909a760b2508165a1886014dbb2bb752b7d19b212cd0941e735'),
  'arm-12.3': 'pio:platformio/toolchain-gccarmnoneeabi@1.120301.0',
  'host': None,
}

# Flags from each platform's verbose build, less debug and diagnostic ones, in the order the
# platform gives them, so a later -std overrides an earlier one as it does there.
ESP = '-fno-rtti -fexceptions -fuse-cxa-atexit -std=gnu++2a -Os -ffunction-sections -fdata-sections -freorder-blocks -fstack-protector -fstrict-volatile-bitfields -fno-jump-tables -fno-tree-switch-conversion'
XTENSA = '-mlongcalls -fno-builtin-memcpy -fno-builtin-memset -fno-builtin-bzero -mdisable-hardware-atomics'
# The PSRAM workaround puts a memw between a store and any later load, so code that loads before
# it stores is smaller and faster on the classic ESP32.
ESP32 = XTENSA + ' -mfix-esp32-psram-cache-issue -mfix-esp32-psram-cache-strategy=memw'
RV32IMC = '-march=rv32imc_zicsr_zifencei -mtune=esp-base'
RV32IMAC = '-march=rv32imac_zicsr_zifencei_zaamo_zalrsc'
PICO = '-fno-exceptions -fno-rtti -std=gnu++23 -Os -ffunction-sections -fdata-sections'

# name: (toolchain, driver, flags, description)
TARGETS = {
  'esp32-a2': ('xtensa-esp-8.4', 'xtensa-esp32-elf-g++', '-std=gnu++11 -fexceptions -fno-rtti -Os -mlongcalls -ffunction-sections -fdata-sections -freorder-blocks -fstack-protector -fstrict-volatile-bitfields -fno-jump-tables -fno-tree-switch-conversion', 'ESP32, arduino-esp32 2.x'),
  'esp32-a3': ('xtensa-esp-14.4', 'xtensa-esp32-elf-g++', ESP32 + ' ' + ESP, 'ESP32, arduino-esp32 3.x'),
  'esp32-a4': ('xtensa-esp-15.2', 'xtensa-esp32-elf-g++', ESP32 + ' ' + ESP + ' -mno-target-align', 'ESP32, arduino-esp32 4.x'),
  'esp32s3-a4': ('xtensa-esp-15.2', 'xtensa-esp32s3-elf-g++', XTENSA + ' ' + ESP + ' -mno-target-align', 'ESP32-S3, arduino-esp32 4.x'),
  'esp32c3-a3': ('riscv-esp-14.4', 'riscv32-esp-elf-g++', RV32IMC + ' ' + ESP, 'ESP32-C3, arduino-esp32 3.x'),
  'esp32c3-a4': ('riscv-esp-15.2', 'riscv32-esp-elf-g++', RV32IMC + ' ' + ESP, 'ESP32-C3, arduino-esp32 4.x'),
  'esp32c5-a4': ('riscv-esp-15.2', 'riscv32-esp-elf-g++', RV32IMAC + ' -mtune=esp-base ' + ESP, 'ESP32-C5, arduino-esp32 4.x'),
  'esp32c6-a4': ('riscv-esp-15.2', 'riscv32-esp-elf-g++', RV32IMAC + ' ' + ESP, 'ESP32-C6, arduino-esp32 4.x'),
  'esp8266': ('xtensa-lx106-10.3', 'xtensa-lx106-elf-g++', '-fno-rtti -std=gnu++17 -fno-exceptions -Os -mlongcalls -mtext-section-literals -falign-functions=4 -ffunction-sections -fdata-sections -free -fipa-pta', 'ESP8266, esp8266 core 3.x'),
  'rp2040': ('arm-pico-16.1', 'arm-none-eabi-g++', PICO + ' -march=armv6-m -mcpu=cortex-m0plus -mthumb', 'RP2040 (Cortex-M0+), arduino-pico'),
  'rp2350': ('arm-pico-16.1', 'arm-none-eabi-g++', PICO + ' -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse', 'RP2350 (Cortex-M33), arduino-pico'),
  'rp2350-rv': ('riscv-pico-16.1', 'riscv32-unknown-elf-g++', PICO + ' -march=rv32imac_zicsr_zifencei_zba_zbb_zbs_zbkb -mabi=ilp32', 'RP2350 (Hazard3), arduino-pico'),
  'stm32f4': ('arm-12.3', 'arm-none-eabi-g++', '-std=gnu++17 -fno-threadsafe-statics -fno-rtti -fno-exceptions -fno-use-cxa-atexit -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os -ffunction-sections -fdata-sections', 'STM32F4 (Cortex-M4F), STM32duino'),
  'host': ('host', 'g++', '-O2 -std=gnu++17', 'x86-64 host'),
}

SECTION = re.compile(r'^\.(text|literal|rodata)')
INSN = re.compile(r'^\s*[0-9a-f]+:\s+(?!(?:[a-z0-9]+\s+)*nop)\S')


def log(*a):
  print(*a, file=sys.stderr)


def pio():
  return shutil.which('pio') or os.path.expanduser('~/.platformio/penv/bin/pio')


def fetch(name):
  """The directory holding the toolchain's compiler drivers, downloading it if need be."""
  url = TOOLCHAINS[name]
  bindir = 'bin'
  if url is None:
    return None
  dest = os.path.join(CACHE, name)
  os.makedirs(CACHE, exist_ok=True)
  if isinstance(url, str) and not os.path.isdir(dest):
    log(f'fetching {name} with pio')
    tmp = tempfile.mkdtemp(dir=CACHE)
    subprocess.run([pio(), 'pkg', 'install', '-g', '--storage-dir', tmp, '--tool', url[4:]], check=True, capture_output=True)
    (pkg,) = [d for d in os.listdir(tmp) if not d.startswith('.')]
    os.rename(os.path.join(tmp, pkg), dest)
    shutil.rmtree(tmp)
  elif not os.path.isdir(dest):
    url, sha = url
    log(f'fetching {name} from {url}')
    tmp = tempfile.mkdtemp(dir=CACHE)
    archive = os.path.join(tmp, os.path.basename(url))
    urllib.request.urlretrieve(url, archive)
    with open(archive, 'rb') as f:
      if hashlib.sha256(f.read()).hexdigest() != sha:
        shutil.rmtree(tmp)
        sys.exit(f'{url} does not match its SHA-256')
    out = os.path.join(tmp, 'x')
    if archive.endswith('.zip'):
      with zipfile.ZipFile(archive) as z:
        z.extractall(out)
    else:
      with tarfile.open(archive) as t:
        t.extractall(out, filter='tar') if hasattr(tarfile, 'data_filter') else t.extractall(out)
    # Archives wrap the toolchain in zero or more directories of their own.
    root = out
    while len(os.listdir(root)) == 1 and os.path.isdir(os.path.join(root, os.listdir(root)[0])) and not os.path.isdir(os.path.join(root, bindir)):
      root = os.path.join(root, os.listdir(root)[0])
    for f in glob.glob(os.path.join(root, bindir, '*')):
      os.chmod(f, os.stat(f).st_mode | 0o111)
    os.rename(root, dest)
    shutil.rmtree(tmp)
  return os.path.join(dest, bindir)


def tool(target, name):
  """The path of a binutil or the compiler driver for a target."""
  chain, driver, _, _ = TARGETS[target]
  prefix = driver[:-len('g++')]
  bindir = fetch(chain)
  return os.path.join(bindir, prefix + name) if bindir else shutil.which(prefix + name)


def cases(groups):
  """(group, impl, file, [ops]) for each case file."""
  out = []
  for f in sorted(glob.glob(os.path.join(CASES, '*.cpp'))):
    group, impl = os.path.basename(f)[:-4].split('_', 1)
    if groups and group not in groups:
      continue
    ops = re.findall(r'^#if CG_IS\((\w+)\)', open(f).read(), re.M)
    out.append((group, impl, f, ops))
  return out


def measure(target, src, op, include, defines, asm_dir, label):
  """{'bytes', 'insns'} for one operation, or {'error'}."""
  _, _, flags, _ = TARGETS[target]
  with tempfile.TemporaryDirectory() as d:
    obj = os.path.join(d, 'op.o')
    cmd = [tool(target, 'g++')] + flags.split() + ['-I', include, '-I', CASES, f'-DCG_SEL_{op}=1'] + defines + ['-c', src, '-o', obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
      return {'error': r.stderr.strip().splitlines()[-1] if r.stderr.strip() else 'failed'}
    size = subprocess.run([tool(target, 'size'), '-A', obj], capture_output=True, text=True, check=True).stdout
    nbytes = sum(int(f[1]) for f in (l.split() for l in size.splitlines()) if len(f) >= 2 and SECTION.match(f[0]) and f[1].isdigit())
    dis = subprocess.run([tool(target, 'objdump'), '-d', '--no-show-raw-insn', obj], capture_output=True, text=True, check=True).stdout
    insns = sum(1 for l in dis.splitlines() if INSN.match(l))
    if insns == 0:
      return {'error': f'{op} compiled to nothing'}
    if asm_dir:
      os.makedirs(os.path.join(asm_dir, target), exist_ok=True)
      with open(os.path.join(asm_dir, target, f'{op}.{label}.s'), 'w') as f:
        f.write(dis)
    return {'bytes': nbytes, 'insns': insns}


def snapshot(rev):
  """The include directory of ntd as of a git revision."""
  d = os.path.join(CACHE, 'rev', rev)
  if not os.path.isdir(d):
    os.makedirs(d)
    archive = subprocess.run(['git', '-C', ROOT, 'archive', rev, 'src'], capture_output=True, check=True).stdout
    subprocess.run(['tar', '-x', '-C', d], input=archive, check=True)
  return os.path.join(d, 'src')


def run(args):
  targets = args.target or list(TARGETS)
  for t in targets:
    if t not in TARGETS:
      sys.exit(f'unknown target {t}; known: {" ".join(TARGETS)}')
  for chain in sorted({TARGETS[t][0] for t in targets}):
    fetch(chain)
  # Each ntd case runs at each NTD_CHECKS level, and as ntd@rev; each baseline once.
  variants = []
  for group, impl, f, ops in cases(args.group):
    if impl == 'ntd':
      variants.append((group, 'ntd', f, ops, os.path.join(ROOT, 'src'), []))
      variants.append((group, 'ntd+trap', f, ops, os.path.join(ROOT, 'src'), ['-DNTD_CHECKS=1']))
      variants.append((group, 'ntd+report', f, ops, os.path.join(ROOT, 'src'), ['-DNTD_CHECKS=2']))
      for v in args.variant:
        label, _, flags = v.partition('=')
        variants.append((group, f'ntd+{label}', f, ops, os.path.join(ROOT, 'src'), [flags]))
      for rev in args.ref:
        variants.append((group, f'ntd@{rev}', f, ops, snapshot(rev), []))
    else:
      variants.append((group, impl, f, ops, os.path.join(ROOT, 'src'), []))
  jobs = {}
  with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    for t in targets:
      for group, label, f, ops, inc, defs in variants:
        for op in ops:
          jobs[(t, group, op, label)] = pool.submit(measure, t, f, op, inc, defs, args.asm, label)
  results = {}
  for (t, group, op, label), fut in jobs.items():
    results.setdefault(t, {}).setdefault(group, {}).setdefault(op, {})[label] = fut.result()
  return results


def baseline_of(row):
  for k, v in row.items():
    if not k.startswith('ntd') and 'bytes' in v:
      return k, v
  return None, None


def report(results, old):
  out = []
  for t, groups in results.items():
    out.append(f'\n## {t}: {TARGETS[t][3]}  [{TARGETS[t][0]}]\n')
    labels = sorted({l for g in groups.values() for row in g.values() for l in row if l.startswith('ntd')})
    head = f'{"op":<20} {"baseline":>16}' + ''.join(f' {l:>16}' for l in labels) + ('  vs old' if old else '')
    out.append(head)
    out.append('-' * len(head))
    for group, rows in groups.items():
      for op, row in rows.items():
        bname, b = baseline_of(row)
        cells = [f'{op:<20}', f'{(b and f"{b["bytes"]}B/{b["insns"]}i") or "-":>16}']
        for l in labels:
          v = row.get(l)
          if not v:
            cells.append(f'{"":>16}')
          elif 'error' in v:
            cells.append(f'{"n/a":>16}')
          else:
            d = f'{v["bytes"] - b["bytes"]:+d}' if b else ''
            cells.append(f'{f"{v["bytes"]}B/{v["insns"]}i {d}":>16}')
        if old:
          o = old.get(t, {}).get(group, {}).get(op, {}).get('ntd')
          n = row.get('ntd')
          cells.append(f'  {n["bytes"] - o["bytes"]:+d}B' if o and n and 'bytes' in o and 'bytes' in n else '')
        out.append(' '.join(cells))
    tot = {}
    for rows in groups.values():
      for row in rows.values():
        _, b = baseline_of(row)
        if not b:
          continue
        for l in ['baseline'] + labels:
          v = b if l == 'baseline' else row.get(l)
          if v and 'bytes' in v:
            tot[l] = tot.get(l, 0) + v['bytes']
    out.append('total where a baseline exists: ' + ', '.join(f'{l} {n}B' for l, n in tot.items()))
  return '\n'.join(out)


def main():
  p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
  p.add_argument('-t', '--target', action='append', help='a target to measure; repeatable; default all')
  p.add_argument('-g', '--group', action='append', help='a case group to measure; repeatable; default all')
  p.add_argument('--ref', action='append', default=[], help='also measure ntd as of this git revision')
  p.add_argument('--variant', action='append', default=[], metavar='NAME=FLAG', help='also measure ntd compiled with this one extra flag, such as -fno-exceptions')
  p.add_argument('--json', help='write the results here')
  p.add_argument('--compare', help='results from an earlier --json, to show the change in ntd')
  p.add_argument('--asm', help='keep each object\'s disassembly under this directory')
  p.add_argument('--list', action='store_true', help='list the targets and exit')
  args = p.parse_args()
  if args.list:
    for t, (chain, _, flags, desc) in TARGETS.items():
      print(f'{t:<12} {desc}  [{chain}]\n             {flags}')
    return
  results = run(args)
  if args.json:
    with open(args.json, 'w') as f:
      json.dump(results, f, indent=1, sort_keys=True)
  old = json.load(open(args.compare)) if args.compare else None
  print(report(results, old))


if __name__ == '__main__':
  main()
