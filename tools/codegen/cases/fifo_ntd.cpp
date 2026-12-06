// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "common.h"

#include <ntd.h>

namespace {
struct E : ntd::forward_list_hook<> {
  int v;
};
using Q = ntd::intrusive_forward_list<E>;
}  // namespace

#if CG_IS(fifo_push_back)
OP void fifo_push_back(Q &q, E &e) {
  q.push_back(e);
}
#endif
#if CG_IS(fifo_pop_front)
OP E *fifo_pop_front(Q &q) {
  return q.empty() ? nullptr : &q.pop_front();
}
#endif
#if CG_IS(fifo_listed)
OP bool fifo_listed(const E &e) {
  return e.is_linked();
}
#endif
#if CG_IS(fifo_queue_once)
OP void fifo_queue_once(Q &q, E &e) {
  if (!e.is_linked()) {
    q.push_back(e);
  }
}
#endif
#if CG_IS(fifo_drain)
OP void fifo_drain(Q &q) {
  while (!q.empty()) {
    service(&q.pop_front());
  }
}
#endif
#if CG_IS(fifo_push_front)
OP void fifo_push_front(Q &q, E &e) {
  q.push_front(e);
}
#endif
#if CG_IS(fifo_erase_after)
OP void fifo_erase_after(Q &q, E &e) {
  q.erase_after(Q::iterator_to(e));
}
#endif
#if CG_IS(fifo_remove_if)
OP std::size_t fifo_remove_if(Q &q) {
  return q.remove_if([](const E &e) {
    return e.v & 1;
  });
}
#endif
#if CG_IS(fifo_clear)
OP void fifo_clear(Q &q) {
  q.clear();
}
#endif
#if CG_IS(fifo_sum)
OP int fifo_sum(const Q &q) {
  int s = 0;
  for (const E &e : q) {
    s += e.v;
  }
  return s;
}
#endif
