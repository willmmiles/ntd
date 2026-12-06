// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// A doubly linked list written out by hand: circular through a sentinel, with a count, and
// unlinked links pointing to themselves.  The baseline for intrusive_list.

#pragma once

#include <cstddef>

namespace hand {
struct link {
  link *next;
  link *prev;
  link() : next(this), prev(this) {}
};

struct list {
  link end;
  std::size_t n = 0;

  bool empty() const {
    return end.next == &end;
  }
  void link_before(link *p, link *x) {
    x->next = p;
    x->prev = p->prev;
    p->prev->next = x;
    p->prev = x;
    ++n;
  }
  void unlink(link *x) {
    x->prev->next = x->next;
    x->next->prev = x->prev;
    x->next = x;
    x->prev = x;
    --n;
  }
};
}  // namespace hand
