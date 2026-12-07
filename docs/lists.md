# Lists

`ntd/intrusive_list.h` provides `intrusive_forward_list` and `intrusive_list`. They link elements through a hook inside each element, so linking allocates nothing and cannot fail. The element's hook decides whether a list owns its elements. Their API follows C++23's `std::forward_list` and `std::list`, without the operations that construct or copy elements, and adds the operations an intrusive list needs.

## Hooks

An element joins a list through a hook, a base class that holds the links:

```cpp
struct connection : ntd::list_hook<> {
  int fd;
};
ntd::intrusive_list<connection> ready;  // links connections the caller owns

struct job : ntd::owning_list_hook<> {
  int id;
};
ntd::intrusive_list<job> queue;  // owns its jobs
```

| Hook | List | Link pointer |
| --- | --- | --- |
| `forward_list_hook<Tag>` | `intrusive_forward_list<T, Tag>` | `T *` |
| `owning_forward_list_hook<Tag, D>` | `intrusive_forward_list<T, Tag>` | `std::unique_ptr<T, D>` |
| `list_hook<Tag>` | `intrusive_list<T, Tag>` | `T *` |
| `owning_list_hook<Tag, D>` | `intrusive_list<T, Tag>` | `std::unique_ptr<T, D>` |

The link pointer is the type a list takes elements as and hands them back as, and it decides what the list does with an element it removes. A forward list hook is one pointer in size and a list hook two; an owning hook adds the size of its deleter, which is nothing when the deleter is empty. `Tag` defaults to `void`. An element that can be on several lists at once inherits one hook per list, each with its own `Tag`.

- **Hooks are public base classes, not members.** A list reaches a hook with `static_cast`, inside its member function bodies, so `T` may be incomplete where the list is declared, as when an element holds a list of its own kind. `static_cast` is also a constant expression, where the pointer arithmetic a member hook needs is not. A member hook named as a template argument, `&T::hook`, fails when `T` is incomplete. Before C++17, a base class stops `T` being an aggregate.
- **An owning hook names its deleter.** `D` defaults to `std::default_delete<T>`, so the link pointer is `std::unique_ptr<T>`. A deleter names the element, which may be incomplete there, as in `struct job : ntd::owning_list_hook<void, pool_delete<job>>`. The hook holds the deleter of the `std::unique_ptr` its element arrived in, and hands it back with the element, so each element keeps its own. An empty deleter has no state to keep, so the hook holds none and makes a new one when it hands the element back. `D` must be default constructible, and move assignable without throwing, as `std::unique_ptr` requires of its deleter.
- **An element has at most one owning hook**, so no two lists own it. A list whose element inherits two owning hooks fails to compile.
- **`is_linked()` is O(1)** and needs no flag. An element with several hooks names the one it asks, as in `static_cast<ntd::list_hook<by_age> &>(p).is_linked()`. The current implementation makes an unlinked hook point to itself; that is not part of the contract.
- **Copying or moving an element does not copy or move its links.** A hook's copy and move constructors make an unlinked hook. Its copy and move assignments leave the target's links untouched, so assigning to a listed element keeps it listed.
- **An element must be unlinked before it is destroyed.** The hook's destructor checks this with `NTD_ASSERT` when `NTD_CHECKS` turns checks on. An owning list unlinks an element before destroying it, so the element's other lists must have unlinked it already. A list declared before its elements is destroyed after them, which breaks this rule; this includes a global list holding globals from another translation unit at exit.
- **Linking an element that is already linked is a precondition violation**, checked with `NTD_ASSERT` when checks are on. A non-owning list links only non-const lvalues; an owning list takes only `std::unique_ptr<T, D>` rvalues.
- **The links are private**, so their names in the element's scope cannot be used by mistake.

## The lists

A list's link pointer decides what happens to the elements it removes, in `erase()`, `clear()`, `remove()`, `remove_if()`, `unique()`, non-member `erase()` and `erase_if()`, assignment and the destructor. A non-owning list unlinks them and does nothing else; the caller keeps track of what it removes, and destroys it, if at all. An owning list unlinks them and destroys them; each element has left the list, with the list's count and last element updated, before it is destroyed, so its destructor sees a valid list. No operation takes a disposer.

`pop_front()`, `pop_back()` and `extract()` hand the element back instead: as `T &` from a non-owning list, and as `std::unique_ptr<T, D>` from an owning one. No operation takes or returns a raw pointer that owns its element.

Neither list is a hook, and neither holds one. Each holds a plain link that is in no element: the forward list's head, which `before_begin()` refers to, and the list's sentinel, which `end()` refers to. Iterators hold link pointers and cast to the element only in `operator*` and `operator->`, so nothing is ever cast from the head or the sentinel. Both lists refer to themselves, so they are not trivially relocatable, and moving or swapping one updates the links that point back at it.

`intrusive_forward_list<T, Tag>` follows `std::forward_list`. It is two pointers: the head link, and the last element, which is the head while the list is empty. The last element lets it add `push_back()`, `back()` and `append_range()`, and makes splicing a whole list O(1). Like `std::forward_list`, it has no `size()` and no `erase()` at an iterator, both of which would be O(n). Removing a known element takes the iterator before it, or `remove_if()`.

`intrusive_list<T, Tag>` follows `std::list`. It is circular through its sentinel, and keeps a count, so `size()` is O(1). Splicing a range from another list counts the range, as in `std::list`; splicing within one list does not.

### Left out

Operations that would construct or copy elements are absent:

- the constructors that take a count, a value or an `initializer_list`, and the copy constructor and copy assignment;
- `emplace` and its variants, `resize`, `assign` and `insert` with a count or a value, and every overload that takes an rvalue `T`;
- `get_allocator()` and `allocator_type`; the lists allocate nothing.

### Changed

- **Insertion takes the link pointer.** A non-owning list takes `T &` and links it. An owning list takes `std::unique_ptr<T, D> &&`, links the element and leaves the pointer null.
- **The range forms take the link pointer too.** They are the iterator-pair constructor, `assign` and `insert` (`insert_after` on `intrusive_forward_list`), and C++23's `from_range` constructor, `assign_range`, `insert_range` (`insert_range_after`), `prepend_range` and `append_range`. In a non-owning list, their iterators must yield `T &`, and each element of the range must be unlinked and appear in it once. In an owning list, their iterators must yield `std::unique_ptr<T, D> &&`, as `std::make_move_iterator` does, and each pointer must be non-null; the list takes each element as it reads it, leaving the pointer null. `ntd::from_range` is `std::from_range` from C++23; before that, ntd defines its own.
- **`pop_front()` and `pop_back()` return the element they remove.** `std` returns `void`, because returning a copy would lose the element if the copy threw. Returning `T &`, or moving a `std::unique_ptr`, cannot throw. Callers that ignore the result are unaffected.
- **Moves are `noexcept`.** `std::list`'s move constructor is not, so that an implementation may allocate its sentinel; a list with no allocator has nothing to fail, so [CONTRIBUTING.md](../CONTRIBUTING.md)'s `noexcept` rule makes it `noexcept`. Its move assignment and `swap` are `noexcept` when the allocator is always equal, which every list without one is. A moved-from list is empty, and move assignment removes the target's elements first, so the source must not belong to one of them; a list moved into itself is left empty.

Everything else is as in std, in every standard: `max_size()`; `remove()`, `remove_if()` and `unique()` returning the number removed, as in C++20; non-member `swap`, `erase` and `erase_if`; `operator==`, with `operator<=>` from C++20 and the ordering operators before it; and the deduction guides from C++17. `remove()` compares elements with `==`, not addresses. An owning list's `remove(value)`, and non-member `erase(c, value)`, destroy the element `value` refers to, if it is one, only after comparing the rest, as libstdc++ does.

### Added

| Operation | Effect |
| --- | --- |
| `hook.is_linked()` | Whether the element is on a list. O(1). |
| `iterator_to(t)` | The iterator to `t`, which must be on a list of this type. Static, O(1). |
| `push_back(t)`, `back()`, `append_range(r)` | On `intrusive_forward_list`. |
| `extract(pos)` | On `intrusive_list`. Unlinks the element and returns it as the link pointer. |
| `extract_after(pos)` | On `intrusive_forward_list`. |

## Exceptions

The lists call the caller's code in comparisons and predicates, in `operator==` and the ordering operators, and in the iterators of the range forms. As in std, element destructors must not throw. When that code throws:

- **The range forms of non-owning lists have no effect**, apart from `assign`'s, below. They link the range into a local list and splice it in once the range is exhausted, so if an iterator throws, the local list's destructor unlinks what it took. The range constructors delegate to the default constructor, so their destructor runs too.
- **The range forms of owning lists keep what they took.** An owning list cannot return an element to a range it has read past, so it links each element into place as it takes it. If an iterator throws, the elements already taken stay in the list, in place and in the range's order, and those not yet reached stay in the range. The range constructors' destructor destroys the elements they took. Callers that need a stronger guarantee pass a range whose iterators do not throw.
- **`assign` and `assign_range` remove the list's elements before they read the range**, in both kinds of list, so if an iterator throws, the list holds only what was taken. In an owning list, the range must not hold pointers that those elements own; to replace a list with part of itself, splice that part into a temporary list first.
- **`remove_if()` and `unique()`** leave the list valid, without the elements already removed.
- **`merge()` and `sort()`** move one element at a time, so every element stays on exactly one of the lists involved, each valid. As in `std::list`, the order of the elements is then unspecified.

Every other operation is `noexcept` where its standard counterpart is, and never throws.

`sort()` is a stable bottom-up merge sort that splices elements in place, so it uses no memory beyond a few pointers and is O(n log n). libstdc++'s `std::list::sort()` keeps an array of 64 lists on the stack.

## `constexpr`

The default constructors of the lists and the hooks are `constexpr` in every standard, so lists and elements with static storage duration are constant initialized and have no initialization order problem. Everything else is `constexpr` from C++20, where the hook's destructor can be, and in owning lists from C++23, where `std::unique_ptr` can be; the tests run in constant evaluation in `native-cxx20` and `native-cxx23`.

## Open questions

- **Shared ownership.** A hook whose link pointer is `std::shared_ptr<T>` is deferred.

## Tests

`test/test_lists/` is ported from libc++'s tests of `std::forward_list` and `std::list`, and keeps their Apache-2.0 WITH LLVM-exception license, whose text is in `test/test_lists/LICENSE.TXT`. The port holds nodes that convert to and from `int`, so libc++'s checks read unchanged. It leaves out the tests of allocators, and of operations that construct or copy elements, which wait for `forward_list` and `list`. libc++ lists every splice of up to three elements case by case; the port generates the same cases in loops. Tests that rearrange elements also check the forward list's last element and the list's backward links, which libc++'s tests have no reason to.

`ntd_lists.cpp` tests the hooks, the additions, constant initialization, and the exception guarantees above. `ntd_owning_lists.cpp` tests owning lists: what they take and hand back, which elements each operation destroys and when, deleters, and the guarantees of their range forms.
