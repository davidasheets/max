/* Copyright (c) 2021 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef SMARTLIST_HPP
#define SMARTLIST_HPP

#include <vector>

#include "smartpointer.hpp"

template <class T>
class SmartList {
    template <class N>
    class ListNode : public SmartObject {
        SmartPointer<N> object;
        SmartPointer<ListNode<N>> next;
        SmartPointer<ListNode<N>> prev;

        friend class SmartList;

    public:
        ListNode() noexcept : object(nullptr) {}
        explicit ListNode(N& object) noexcept : object(object) {}
        ~ListNode() noexcept override = default;

        inline void InsertAfter(ListNode<N>& node) noexcept {
            node.next = this->next;
            node.prev = this;
            this->next->prev = node;
            this->next = node;
        }

        inline void InsertBefore(ListNode<N>& node) noexcept {
            node.prev = this->prev;
            node.next = this;
            this->prev->next = node;
            this->prev = node;
        }

        inline void RemoveSelf() noexcept {
            SmartPointer<ListNode<T>> backup(this);

            this->prev->next = this->next;
            this->next->prev = this->prev;
        }

        [[nodiscard]] inline N* Get() const noexcept { return object.Get(); }
    };

    uint32_t count{0};
    // changed by every insertion, removal and reordering, so a cache built from the list can tell it is out of date
    uint32_t version{0};
    SmartPointer<ListNode<T>> list_node;

    [[nodiscard]] inline ListNode<T>& Get(int64_t index) const noexcept {
        Iterator it;

        if (index >= (count / 2)) {
            index = count - index - 1;

            for (it = --End(); index > 0; --it) {
                --index;
            }

        } else {
            for (it = Begin(); index > 0; ++it) {
                --index;
            }
        }

        return it.GetNode();
    }

public:
    class ListIterator : public SmartPointer<ListNode<T>> {
        friend class SmartList;

        [[nodiscard]] ListNode<T>& GetNode() const noexcept { return *this->Get(); }

    protected:
        ListIterator(const ListNode<T>* object) noexcept : SmartPointer<ListNode<T>>(object) {}
        ListIterator(ListNode<T>& object) noexcept : SmartPointer<ListNode<T>>(object) {}
        ListIterator(const ListNode<T>& object) noexcept : SmartPointer<ListNode<T>>(object) {}
        ListIterator(SmartPointer<ListNode<T>>& object) noexcept : SmartPointer<ListNode<T>>(object) {}
        ListIterator(const SmartPointer<ListNode<T>>& object) noexcept : SmartPointer<ListNode<T>>(object) {}

    public:
        ListIterator() noexcept : SmartPointer<ListNode<T>>() {}
        [[gnu::always_inline]] ListIterator(ListIterator& other) noexcept
            : SmartPointer<ListNode<T>>(other.GetNode()) {}
        [[gnu::always_inline]] ListIterator(const ListIterator& other) noexcept
            : SmartPointer<ListNode<T>>(other.GetNode()) {}

        [[gnu::always_inline]] inline T& operator*() const noexcept { return *(this->Get()->Get()); }

        [[gnu::always_inline]] inline ListIterator& operator++() noexcept {
            // must not use operator=(ConstReference other) as the node could be deleted
            SmartPointer<ListNode<T>>::operator=(*this->Get()->next);
            return *this;
        }

        [[gnu::always_inline]] inline ListIterator& operator--() noexcept {
            // must not use operator=(ConstReference other) as the node could be deleted
            SmartPointer<ListNode<T>>::operator=(*this->Get()->prev);
            return *this;
        }

        inline bool operator==(std::nullptr_t) = delete;
        inline bool operator!=(std::nullptr_t) = delete;
        inline operator bool() = delete;
    };

    using Iterator = SmartList<T>::ListIterator;
    using Compare = bool (*)(const Iterator& lhs, const Iterator& rhs);

    SmartList() noexcept : list_node(new (std::nothrow) ListNode<T>()) {
        list_node->next = list_node;
        list_node->prev = list_node;
    }

    SmartList(const SmartList<T>& other) noexcept : list_node(new (std::nothrow) ListNode<T>()) {
        list_node->next = list_node;
        list_node->prev = list_node;

        for (auto it = other.Begin(), it_end = other.End(); it != it_end; ++it) {
            PushBack(*it);
        }
    }

    ~SmartList() noexcept { Clear(); }

    [[nodiscard]] inline Iterator Begin() noexcept { return Iterator(list_node->next); }
    [[nodiscard]] inline Iterator Begin() const noexcept { return Iterator(list_node->next); }
    [[nodiscard]] inline Iterator End() noexcept { return Iterator(list_node); }
    [[nodiscard]] inline Iterator End() const noexcept { return Iterator(list_node); }
    [[nodiscard]] inline T& Front() const noexcept { return *Begin(); }
    [[nodiscard]] inline T& Back() const noexcept { return *(--End()); }

    /* compatibility interfaces */
    [[nodiscard]] inline Iterator begin() noexcept { return Iterator(list_node->next); }
    [[nodiscard]] inline Iterator begin() const noexcept { return Iterator(list_node->next); }
    [[nodiscard]] inline Iterator end() noexcept { return Iterator(list_node); }
    [[nodiscard]] inline Iterator end() const noexcept { return Iterator(list_node); }

    inline void PushBack(T& object) noexcept {
        End()->InsertBefore(*(new (std::nothrow) ListNode<T>(object)));
        ++count;
        ++version;
    }

    inline void PushFront(T& object) noexcept {
        Begin()->InsertBefore(*(new (std::nothrow) ListNode<T>(object)));
        ++count;
        ++version;
    }

    inline void InsertAfter(Iterator& position, T& object) noexcept {
        if (position == list_node || position.Get() == nullptr) {
            PushFront(object);

        } else {
            position->InsertAfter(*(new (std::nothrow) ListNode<T>(object)));
            ++count;
            ++version;
        }
    }

    inline void InsertBefore(Iterator& position, T& object) noexcept {
        if (position == list_node || position.Get() == nullptr) {
            PushBack(object);

        } else {
            position->InsertBefore(*(new (std::nothrow) ListNode<T>(object)));
            ++count;
            ++version;
        }
    }

    /* Item 195: the nodes and objects of a list in order, kept by the caller of ForEachUnlessSkipped while the list
     * stays the same (its version)
     */
    struct StepCache {
        bool valid{false};
        uint32_t version{0};
        std::vector<ListNode<T>*> nodes;
        std::vector<T*> objects;
    };

    /* Item 195: the same as
     *     for (auto it = Begin(), it_end = End(); it != it_end; ++it) { if (!skip(*it)) { process(*it); } }
     * for a long list walked again and again (every unit, every tick) of which few objects are processed: while the
     * list is unchanged its objects are read from the cache, the next ones fetched ahead, without the node and
     * reference count of each step. Once process() changes the list, the rest is walked from the node of the processed
     * object exactly as the loop above walks it. skip() must not change the list.
     */
    template <typename Skip, typename Process>
    inline void ForEachUnlessSkipped(StepCache& cache, Skip&& skip, Process&& process) {
        if (!cache.valid || cache.version != version) {
            cache.nodes.clear();
            cache.objects.clear();

            const ListNode<T>* const sentinel = list_node.Get();

            for (ListNode<T>* node = sentinel->next.Get(); node != sentinel; node = node->next.Get()) {
                cache.nodes.push_back(node);
                cache.objects.push_back(node->Get());
            }

            cache.valid = true;
            cache.version = version;
        }

        constexpr size_t ahead{8};
        const size_t size = cache.objects.size();
        const uint32_t walk_version = version;

        for (size_t i = 0; i < size; ++i) {
            if (i + ahead < size) {
                __builtin_prefetch(cache.objects[i + ahead]);
            }

            T& object = *cache.objects[i];

            if (skip(object)) {
                continue;
            }

            Iterator it(*cache.nodes[i]);

            process(object);

            if (version != walk_version) {
                for (++it; it != End(); ++it) {
                    if (!skip(*it)) {
                        process(*it);
                    }
                }

                return;
            }
        }
    }

    /* walks the raw node pointers without reference-count updates; caller must not mutate the list during iteration */
    template <typename Fn>
    inline void ForEachRaw(Fn&& fn) const {
        const ListNode<T>* const sentinel = list_node.Get();

        for (ListNode<T>* node = sentinel->next.Get(); node != sentinel; node = node->next.Get()) {
            fn(*node->Get());
        }
    }

    /* the first object for which \p pred is true, or nullptr; walks the raw node pointers like ForEachRaw, so \p pred
     * must not change the list
     */
    template <typename Pred>
    [[nodiscard]] inline T* FindRaw(Pred&& pred) const {
        const ListNode<T>* const sentinel = list_node.Get();

        for (ListNode<T>* node = sentinel->next.Get(); node != sentinel; node = node->next.Get()) {
            if (pred(*node->Get())) {
                return node->Get();
            }
        }

        return nullptr;
    }

    /* true when \p pred is true for an object, the walk ends there; \p pred may change the list only in the call that
     * returns true
     */
    template <typename Pred>
    [[nodiscard]] inline bool AnyRaw(Pred&& pred) const {
        const ListNode<T>* const sentinel = list_node.Get();

        for (ListNode<T>* node = sentinel->next.Get(); node != sentinel; node = node->next.Get()) {
            if (pred(*node->Get())) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] inline Iterator Find(T& object) const noexcept {
        /* walks the raw node pointers: an iterator step copies a smart pointer (two reference count updates per node),
         * which made searching long lists (the task list of the computer players) one of the costliest things in a turn
         */
        const ListNode<T>* const sentinel = list_node.Get();

        for (ListNode<T>* node = sentinel->next.Get(); node != sentinel; node = node->next.Get()) {
            if (node->Get() == &object) {
                return Iterator(*node);
            }
        }

        return End();
    }

    inline void Sort(Compare compare) noexcept {
        if (GetCount() > 1) {
            Sort(0, GetCount() - 1, compare);
        }
    }

    /* like Find, searching from the end: for lists where an object to remove is usually one of the last appended */
    [[nodiscard]] inline Iterator FindFromEnd(T& object) const noexcept {
        const ListNode<T>* const sentinel = list_node.Get();

        for (ListNode<T>* node = sentinel->prev.Get(); node != sentinel; node = node->prev.Get()) {
            if (node->Get() == &object) {
                return Iterator(*node);
            }
        }

        return End();
    }

    /* removes the last occurrence of the object, for lists that hold an object once and remove recent ones most */
    inline bool RemoveFromEnd(T& object) noexcept {
        Iterator it = FindFromEnd(object);

        if (it != End()) {
            Erase(it);

            return true;
        }

        return false;
    }

    inline bool Remove(T& object) noexcept {
        bool result{false};
        Iterator it = Find(object);

        if (it != End()) {
            Erase(it);
            result = true;

        } else {
            result = false;
        }

        return result;
    }

    inline void Remove(Iterator position) noexcept {
        Iterator it = Find(*position);

        if (it != End()) {
            Erase(it);
        }
    }

    /* removes the element of an iterator that was kept since the element was inserted; the element must still be in
     * this list
     */
    inline void RemoveAt(const Iterator& position) noexcept { Erase(position); }

    inline void Clear() noexcept {
        while (Begin() != End()) {
            Erase(Begin());
        }

        SDL_assert(count == 0 && Begin() == End());
    }

    [[nodiscard]] inline uint32_t GetCount() const noexcept {
        SDL_assert(count == 0 ? Begin() == End() : true);

        return count;
    }

    [[nodiscard]] inline uint32_t GetVersion() const noexcept { return version; }

    inline SmartList<T>& operator=(const SmartList<T>& other) {
        if (this == &other) {
            return *this;
        }

        Clear();

        for (auto it = other.Begin(), it_end = other.End(); it != it_end; ++it) {
            PushBack(*it);
        }

        return *this;
    }

    [[nodiscard]] inline T& operator[](uint32_t index) const noexcept {
        SDL_assert(index < count);

        return *Get(index).Get();
    }

private:
    inline void Erase(Iterator position) noexcept {
        if (list_node != position.Get()) {
            position->RemoveSelf();
            --count;
            ++version;
        }

        SDL_assert(count == 0 ? Begin() == End() : true);
    }

    inline void Swap(int64_t lhs, int64_t rhs) noexcept {
        if (lhs == rhs) {
            return;
        }

        ++version;

        SmartPointer<T> object = Get(lhs).object;
        Get(lhs).object = Get(rhs).object;
        Get(rhs).object = object;
    }

    uint32_t Partition(int64_t low, int64_t high, Compare compare) noexcept {
        ListNode<T>& pivot = Get(high);
        int64_t index{static_cast<int64_t>(low) - 1};

        for (int64_t j{low}; j < high; ++j) {
            if (compare(Get(j), pivot)) {
                ++index;
                Swap(index, j);
            }
        }

        Swap(index + 1, high);

        return index + 1;
    }

    inline void Sort(int64_t low, int64_t high, Compare compare) noexcept {
        if (low < high) {
            const int64_t pivot = Partition(low, high, compare);

            Sort(low, pivot - 1, compare);
            Sort(pivot + 1, high, compare);
        }
    }
};

#endif /* SMARTLIST_HPP */
