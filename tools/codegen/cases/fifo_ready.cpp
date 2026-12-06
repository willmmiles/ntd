// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// ready_fifo, from AsyncTCP's ready-list branch, by Will Miles, who offers it here under MIT.

#include "common.h"

namespace {
// A FIFO linked through T::_ready_next, which points back at its own object while that is
// on no list.  It does not own what it holds.
template<typename T> struct ready_fifo {
  T *head = nullptr;
  T **tail = &head;

  static bool listed(const T *t) {
    return t->_ready_next != t;
  }

  void push_back(T *t) {
    t->_ready_next = nullptr;
    *tail = t;
    tail = &t->_ready_next;
  }

  T *pop_front() {
    T *t = head;
    if (t) {
      head = t->_ready_next;
      if (!head) {
        tail = &head;
      }
      t->_ready_next = t;
    }
    return t;
  }
};

struct E {
  E *_ready_next = this;
  int v;
};
using Q = ready_fifo<E>;
}  // namespace

#if CG_IS(fifo_push_back)
OP void fifo_push_back(Q &q, E &e) {
  q.push_back(&e);
}
#endif
#if CG_IS(fifo_pop_front)
OP E *fifo_pop_front(Q &q) {
  return q.pop_front();
}
#endif
#if CG_IS(fifo_listed)
OP bool fifo_listed(const E &e) {
  return Q::listed(&e);
}
#endif
#if CG_IS(fifo_queue_once)
OP void fifo_queue_once(Q &q, E &e) {
  if (!Q::listed(&e)) {
    q.push_back(&e);
  }
}
#endif
#if CG_IS(fifo_drain)
OP void fifo_drain(Q &q) {
  while (E *e = q.pop_front()) {
    service(e);
  }
}
#endif
