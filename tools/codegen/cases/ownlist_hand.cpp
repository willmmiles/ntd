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

#if CG_IS(ownlist_push_back)
OP void ownlist_push_back(Q &q, E *e) {
  q.link_before(&q.end, e);
}
#endif
#if CG_IS(ownlist_pop_front)
OP E *ownlist_pop_front(Q &q) {
  if (q.empty()) {
    return nullptr;
  }
  hand::link *x = q.end.next;
  q.unlink(x);
  return static_cast<E *>(x);
}
#endif
#if CG_IS(ownlist_erase)
OP void ownlist_erase(Q &q, E &e) {
  q.unlink(&e);
  delete &e;
}
#endif
#if CG_IS(ownlist_drain)
OP void ownlist_drain(Q &q) {
  while (!q.empty()) {
    E *e = static_cast<E *>(q.end.next);
    q.unlink(e);
    service(e);
    delete e;
  }
}
#endif
#if CG_IS(ownlist_remove_if)
OP void ownlist_remove_if(Q &q) {
  for (hand::link *x = q.end.next; x != &q.end;) {
    hand::link *next = x->next;
    if (static_cast<E *>(x)->v & 1) {
      q.unlink(x);
      delete static_cast<E *>(x);
    }
    x = next;
  }
}
#endif
#if CG_IS(ownlist_clear)
OP void ownlist_clear(Q &q) {
  while (!q.empty()) {
    hand::link *x = q.end.next;
    q.unlink(x);
    delete static_cast<E *>(x);
  }
}
#endif
