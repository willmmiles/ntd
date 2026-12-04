# Lists

`ntd/intrusive_list.h` provides `intrusive_forward_list` and `intrusive_list`. They link objects that the caller owns, so they never allocate and no operation on them can fail. Their API follows C++23's `std::forward_list` and `std::list`, without the operations that construct, copy or destroy elements, and adds the operations an intrusive list needs.

## Hooks

An element joins a list through a hook, a base class that holds the links:

```cpp
struct job : ntd::list_hook<> {
  int id;
};
ntd::intrusive_list<job> queue;
```

`ntd::forward_list_hook<Tag>` serves `intrusive_forward_list<T, Tag>` and holds one pointer. `ntd::list_hook<Tag>` serves `intrusive_list<T, Tag>` and holds two. `Tag` defaults to `void`. An element that can be on several lists at once inherits one hook per list, each with its own `Tag`.

- **Hooks are public base classes, not members.** A list reaches a hook with `static_cast`, inside its member function bodies, so `T` may be incomplete where the list is declared, as when an element holds a list of its own kind. `static_cast` is also a constant expression, where the pointer arithmetic a member hook needs is not. A member hook named as a template argument, `&T::hook`, fails when `T` is incomplete. Before C++17, a base class stops `T` being an aggregate.
- **An unlinked hook points to itself**, so `is_linked()` costs a comparison and needs no flag, as in AsyncTCP's `ready_fifo`. An element with several hooks names the one it asks, as in `static_cast<ntd::list_hook<by_age> &>(p).is_linked()`.
- **Copying or moving an element does not copy or move its links.** A hook's copy and move constructors make an unlinked hook. Its copy and move assignments leave the target's links untouched, so assigning to a listed element keeps it listed.
- **An element must be unlinked before it is destroyed.** The hook's destructor checks this with `NTD_ASSERT`. A list declared before its elements is destroyed after them, so the check fails; this includes a global list holding globals from another translation unit at exit.
- **Linking an element that is already linked is a precondition violation**, checked with `NTD_ASSERT`. Linking a const object or an rvalue does not compile.
- **The links are private**, so their names in the element's scope cannot be used by mistake.

## The lists

A list does not own its elements. Removing an element from a list unlinks it and does nothing else; the caller destroys it, if at all. The destructor, `clear()` and the other operations that remove elements leave each removed hook unlinked.

Neither list is a hook, and neither holds one. Each holds a plain link that is in no element: the forward list's head, which `before_begin()` refers to, and the list's sentinel, which `end()` refers to. Iterators hold link pointers and cast to the element only in `operator*` and `operator->`, so nothing is ever cast from the head or the sentinel. Both lists refer to themselves, so they are not trivially relocatable, and moving or swapping one updates the links that point back at it.

`intrusive_forward_list<T, Tag>` follows `std::forward_list`. It is two pointers: the head link, and the last element, which is the head while the list is empty. The last element lets it add `push_back()`, `back()` and `append_range()`, and makes splicing a whole list O(1). Like `std::forward_list`, it has no `size()` and no `erase()` at an iterator, both of which would be O(n). Removing a known element takes the iterator before it, or `remove_if()`.

`intrusive_list<T, Tag>` follows `std::list`. It is circular through its sentinel, and keeps a count, so `size()` is O(1). Splicing a range from another list counts the range, as in `std::list`; splicing within one list does not.

### Left out

Operations that would construct, copy or destroy elements are absent:

- the constructors that take a count, a value or an `initializer_list`, and the copy constructor and copy assignment;
- `emplace` and its variants, `resize`, `assign` and `insert` with a count or a value, and every overload that takes an rvalue `T`;
- `get_allocator()` and `allocator_type`; the lists allocate nothing.

### Changed

- **Insertion takes an lvalue, `T &`, and links it.** The range forms link each element the range refers to: the iterator-pair constructor, `assign` and `insert` (`insert_after` on `intrusive_forward_list`), and C++23's `from_range` constructor, `assign_range`, `insert_range` (`insert_range_after`), `prepend_range` and `append_range`. Their iterators must yield `T &`. Each element of the range must be unlinked and appear in it once. `ntd::from_range` is `std::from_range` from C++23; before that, ntd defines its own.
- **Moves are `noexcept`.** `std::list`'s move constructor is not, so that an implementation may allocate its sentinel; a list with no allocator has nothing to fail, so [CONTRIBUTING.md](../CONTRIBUTING.md)'s `noexcept` rule makes it `noexcept`. Its move assignment and `swap` are `noexcept` when the allocator is always equal, which every list without one is. A moved-from list is empty, and move assignment unlinks the target's elements first.

Everything else is as in std, in every standard: `max_size()`; `remove()`, `remove_if()` and `unique()` returning the number removed, as in C++20; non-member `swap`, `erase` and `erase_if`; `operator==`, with `operator<=>` from C++20 and the ordering operators before it; and the deduction guides from C++17. `remove()` compares elements with `==`, not addresses.

### Added

| Operation | Effect |
| --- | --- |
| `hook.is_linked()` | Whether the element is on a list. O(1). |
| `iterator_to(t)` | The iterator to `t`, which must be on a list of this type. Static, O(1). |
| `push_back(t)`, `back()`, `append_range(r)` | On `intrusive_forward_list`. |
| `clear_and_dispose(d)` | Unlinks the first element, calls `d(&t)`, and repeats until the list is empty. |
| `erase_and_dispose(pos, d)`, `erase_and_dispose(first, last, d)` | On `intrusive_list`. Returns the iterator after. |
| `erase_after_and_dispose(pos, d)`, `erase_after_and_dispose(first, last, d)` | On `intrusive_forward_list`. |
| `remove_and_dispose_if(pred, d)`, `unique_and_dispose(d)`, `unique_and_dispose(pred, d)` | As `remove_if()` and `unique()`. Return the number disposed. |

Disposers let callers that own their elements, and the owning lists to come, free elements as they leave. Each element is unlinked, with the list's count and last element updated, before its disposer runs, so a disposer may destroy it, and one that throws leaves the list valid.

The owning lists' `remove(value)` cannot pass `value` to `remove_and_dispose_if()` in a predicate, because `value` may be an element, which would be freed while later elements are still compared with it. They dispose of that element last, as libstdc++ does.

## Exceptions

The lists call the caller's code in comparisons, predicates and disposers, in `operator==` and the ordering operators, and in the iterators of the range forms. When that code throws:

- **The range forms have no effect.** They link the range into a local list and splice it in once the range is exhausted, so if an iterator throws, the local list's destructor unlinks what it took. The range constructors delegate to the default constructor, so their destructor runs too.
- **`remove_if()`, `unique()` and the dispose forms** leave the list valid, without the elements already removed.
- **`merge()` and `sort()`** move one element at a time, so every element stays on exactly one of the lists involved, each valid. As in `std::list`, the order of the elements is then unspecified.

Every other operation is `noexcept` where its standard counterpart is, and never throws.

`sort()` is a stable bottom-up merge sort that splices elements in place, so it uses no memory beyond a few pointers and is O(n log n). libstdc++'s `std::list::sort()` keeps an array of 64 lists on the stack.

## `constexpr`

The default constructors of the lists and the hooks are `constexpr` in every standard, so lists and elements with static storage duration are constant initialized and have no initialization order problem. Everything else is `constexpr` from C++20, where the hook's destructor can be; the tests run in constant evaluation in `native-cxx20` and `native-cxx23`.

## Tests

`test/test_lists/` is ported from libc++'s tests of `std::forward_list` and `std::list`, and keeps their Apache-2.0 WITH LLVM-exception license, whose text is in `test/test_lists/LICENSE.TXT`. The port holds nodes that convert to and from `int`, so libc++'s checks read unchanged. It leaves out the tests of allocators, and of operations that construct, copy or destroy elements, which wait for `forward_list` and `list`. libc++ lists every splice of up to three elements case by case; the port generates the same cases in loops. Tests that rearrange elements also check the forward list's last element and the list's backward links, which libc++'s tests have no reason to.

`ntd_lists.cpp` tests the hooks, the additions, constant initialization, and the exception guarantees above.
