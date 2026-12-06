// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "common.h"

#include <ntd.h>

namespace {
struct E : ntd::list_hook<> {
  int v;
};
using Q = ntd::intrusive_list<E>;
}  // namespace

#if CG_IS(list_push_back)
OP void list_push_back(Q &q, E &e) {
  q.push_back(e);
}
#endif
#if CG_IS(list_push_front)
OP void list_push_front(Q &q, E &e) {
  q.push_front(e);
}
#endif
#if CG_IS(list_pop_front)
OP E *list_pop_front(Q &q) {
  return q.empty() ? nullptr : &q.pop_front();
}
#endif
#if CG_IS(list_pop_back)
OP E *list_pop_back(Q &q) {
  return q.empty() ? nullptr : &q.pop_back();
}
#endif
#if CG_IS(list_erase)
OP void list_erase(Q &q, E &e) {
  q.erase(Q::iterator_to(e));
}
#endif
#if CG_IS(list_cancel)
OP void list_cancel(Q &q, E &e) {
  if (e.is_linked()) {
    q.erase(Q::iterator_to(e));
  }
}
#endif
#if CG_IS(list_drain)
OP void list_drain(Q &q) {
  while (!q.empty()) {
    service(&q.pop_front());
  }
}
#endif
#if CG_IS(list_remove_if)
OP std::size_t list_remove_if(Q &q) {
  return q.remove_if([](const E &e) {
    return e.v & 1;
  });
}
#endif
#if CG_IS(list_clear)
OP void list_clear(Q &q) {
  q.clear();
}
#endif
#if CG_IS(list_splice_all)
OP void list_splice_all(Q &a, Q &b) {
  a.splice(a.cend(), b);
}
#endif
#if CG_IS(list_sum)
OP int list_sum(const Q &q) {
  int s = 0;
  for (const E &e : q) {
    s += e.v;
  }
  return s;
}
#endif
#if CG_IS(list_size)
OP std::size_t list_size(const Q &q) {
  return q.size();
}
#endif
