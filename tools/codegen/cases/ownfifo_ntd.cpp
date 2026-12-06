// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "common.h"

#include <ntd.h>

namespace {
struct E : ntd::owning_forward_list_hook<> {
  int v;
};
using Q = ntd::intrusive_forward_list<E>;
}  // namespace

#if CG_IS(ownfifo_push_back)
OP void ownfifo_push_back(Q &q, E *e) {
  q.push_back(std::unique_ptr<E>(e));
}
#endif
#if CG_IS(ownfifo_push_front)
OP void ownfifo_push_front(Q &q, E *e) {
  q.push_front(std::unique_ptr<E>(e));
}
#endif
#if CG_IS(ownfifo_pop_front)
OP E *ownfifo_pop_front(Q &q) {
  return q.empty() ? nullptr : q.pop_front().release();
}
#endif
#if CG_IS(ownfifo_drain)
OP void ownfifo_drain(Q &q) {
  while (!q.empty()) {
    std::unique_ptr<E> e = q.pop_front();
    service(e.get());
  }
}
#endif
#if CG_IS(ownfifo_remove_if)
OP void ownfifo_remove_if(Q &q) {
  q.remove_if([](const E &e) {
    return e.v & 1;
  });
}
#endif
#if CG_IS(ownfifo_clear)
OP void ownfifo_clear(Q &q) {
  q.clear();
}
#endif
