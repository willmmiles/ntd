// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// SimpleIntrusiveList, from AsyncTCP, by Will Miles, who offers it here under MIT.

#include "common.h"

#include <type_traits>
#include <utility>

namespace {
template<typename T> class SimpleIntrusiveList {
  static_assert(std::is_same<decltype(std::declval<T>().next), T *>::value, "Template type must have public 'T* next' member");

public:
  typedef T value_type;
  typedef value_type *value_ptr_type;
  typedef value_ptr_type *value_ptr_ptr_type;

  static void delete_list(value_ptr_type chain) {
    while (chain) {
      auto t = chain;
      chain = chain->next;
      delete t;
    }
  }

  SimpleIntrusiveList() : _head(nullptr), _tail(&_head), _size(0) {}
  ~SimpleIntrusiveList() {
    clear();
  }

  inline void push_back(value_ptr_type obj) {
    if (obj) {
      *_tail = obj;
      _tail = &obj->next;
      ++_size;
    }
  }

  inline void push_front(value_ptr_type obj) {
    if (obj) {
      if (_head == nullptr) {
        _tail = &obj->next;
      }
      obj->next = _head;
      _head = obj;
      ++_size;
    }
  }

  inline value_ptr_type pop_front() {
    auto rv = _head;
    if (_head) {
      if (_tail == &_head->next) {
        _tail = &_head;
      }
      _head = _head->next;
      --_size;
    }
    return rv;
  }

  inline void clear() {
    delete_list(_head);
    _head = nullptr;
    _tail = &_head;
    _size = 0;
  }

  template<typename function_type> inline value_ptr_type remove_if(const function_type &condition) {
    value_ptr_type removed = nullptr;
    value_ptr_ptr_type current_ptr = &_head;
    while (*current_ptr != nullptr) {
      value_ptr_type current = *current_ptr;
      if (condition(*current)) {
        *current_ptr = current->next;
        if (current->next == nullptr) {
          _tail = current_ptr;
        }
        --_size;
        current->next = removed;
        removed = current;
      } else {
        current_ptr = &(*current_ptr)->next;
      }
    }
    return removed;
  }

private:
  value_ptr_type _head;
  value_ptr_ptr_type _tail;
  size_t _size;
};

struct E {
  E *next = nullptr;
  int v;
};
using Q = SimpleIntrusiveList<E>;
}  // namespace

#if CG_IS(ownfifo_push_back)
OP void ownfifo_push_back(Q &q, E *e) {
  q.push_back(e);
}
#endif
#if CG_IS(ownfifo_push_front)
OP void ownfifo_push_front(Q &q, E *e) {
  q.push_front(e);
}
#endif
#if CG_IS(ownfifo_pop_front)
OP E *ownfifo_pop_front(Q &q) {
  return q.pop_front();
}
#endif
#if CG_IS(ownfifo_drain)
OP void ownfifo_drain(Q &q) {
  while (E *e = q.pop_front()) {
    service(e);
    delete e;
  }
}
#endif
#if CG_IS(ownfifo_remove_if)
OP void ownfifo_remove_if(Q &q) {
  Q::delete_list(q.remove_if([](const E &e) {
    return e.v & 1;
  }));
}
#endif
#if CG_IS(ownfifo_clear)
OP void ownfifo_clear(Q &q) {
  q.clear();
}
#endif
