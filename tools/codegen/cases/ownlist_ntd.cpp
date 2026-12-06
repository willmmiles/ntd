// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "common.h"

#include <ntd.h>

namespace {
struct E : ntd::owning_list_hook<> {
  int v;
};
using Q = ntd::intrusive_list<E>;
}  // namespace

#if CG_IS(ownlist_push_back)
OP void ownlist_push_back(Q &q, E *e) {
  q.push_back(std::unique_ptr<E>(e));
}
#endif
#if CG_IS(ownlist_pop_front)
OP E *ownlist_pop_front(Q &q) {
  return q.empty() ? nullptr : q.pop_front().release();
}
#endif
#if CG_IS(ownlist_erase)
OP void ownlist_erase(Q &q, E &e) {
  q.erase(Q::iterator_to(e));
}
#endif
#if CG_IS(ownlist_drain)
OP void ownlist_drain(Q &q) {
  while (!q.empty()) {
    std::unique_ptr<E> e = q.pop_front();
    service(e.get());
  }
}
#endif
#if CG_IS(ownlist_remove_if)
OP void ownlist_remove_if(Q &q) {
  q.remove_if([](const E &e) {
    return e.v & 1;
  });
}
#endif
#if CG_IS(ownlist_clear)
OP void ownlist_clear(Q &q) {
  q.clear();
}
#endif
