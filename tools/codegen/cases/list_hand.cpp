// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "common.h"
#include "list_hand.h"

namespace {
struct E : hand::link {
  int v;
};
using Q = hand::list;
}  // namespace

#if CG_IS(list_push_back)
OP void list_push_back(Q &q, E &e) {
  q.link_before(&q.end, &e);
}
#endif
#if CG_IS(list_push_front)
OP void list_push_front(Q &q, E &e) {
  q.link_before(q.end.next, &e);
}
#endif
#if CG_IS(list_pop_front)
OP E *list_pop_front(Q &q) {
  if (q.empty()) {
    return nullptr;
  }
  hand::link *x = q.end.next;
  q.unlink(x);
  return static_cast<E *>(x);
}
#endif
#if CG_IS(list_pop_back)
OP E *list_pop_back(Q &q) {
  if (q.empty()) {
    return nullptr;
  }
  hand::link *x = q.end.prev;
  q.unlink(x);
  return static_cast<E *>(x);
}
#endif
#if CG_IS(list_erase)
OP void list_erase(Q &q, E &e) {
  q.unlink(&e);
}
#endif
#if CG_IS(list_cancel)
OP void list_cancel(Q &q, E &e) {
  if (e.next != &e) {
    q.unlink(&e);
  }
}
#endif
#if CG_IS(list_drain)
OP void list_drain(Q &q) {
  while (!q.empty()) {
    hand::link *x = q.end.next;
    q.unlink(x);
    service(static_cast<E *>(x));
  }
}
#endif
#if CG_IS(list_remove_if)
OP std::size_t list_remove_if(Q &q) {
  std::size_t r = 0;
  for (hand::link *x = q.end.next; x != &q.end;) {
    hand::link *next = x->next;
    if (static_cast<E *>(x)->v & 1) {
      q.unlink(x);
      ++r;
    }
    x = next;
  }
  return r;
}
#endif
#if CG_IS(list_clear)
OP void list_clear(Q &q) {
  for (hand::link *x = q.end.next; x != &q.end;) {
    hand::link *next = x->next;
    x->next = x;
    x->prev = x;
    x = next;
  }
  q.end.next = &q.end;
  q.end.prev = &q.end;
  q.n = 0;
}
#endif
#if CG_IS(list_splice_all)
OP void list_splice_all(Q &a, Q &b) {
  if (b.empty()) {
    return;
  }
  hand::link *f = b.end.next;
  hand::link *l = b.end.prev;
  f->prev = a.end.prev;
  a.end.prev->next = f;
  l->next = &a.end;
  a.end.prev = l;
  a.n += b.n;
  b.end.next = &b.end;
  b.end.prev = &b.end;
  b.n = 0;
}
#endif
#if CG_IS(list_sum)
OP int list_sum(const Q &q) {
  int s = 0;
  for (const hand::link *x = q.end.next; x != &q.end; x = x->next) {
    s += static_cast<const E *>(x)->v;
  }
  return s;
}
#endif
#if CG_IS(list_size)
OP std::size_t list_size(const Q &q) {
  return q.n;
}
#endif
