#pragma once
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>
#include "core/document/shape.hpp"

// The shapes of a drawing in drawing order, bottom first, as a read-only list that
// looks like a vector of shapes: size(), [], front(), back(), begin(), end(). It
// holds pointers into the document, so it is valid until the next edit (as an
// iterator into a vector would be). Groups and layers are not in it; see
// Drawing::document().
class ShapeList
{
public:
    using Pointers = std::vector<const Shape*>;

    class iterator
    {
    public:
        using iterator_category = std::random_access_iterator_tag;
        using value_type = Shape;
        using difference_type = std::ptrdiff_t;
        using pointer = const Shape*;
        using reference = const Shape&;
        iterator() = default;
        explicit iterator(Pointers::const_iterator it) : it_(it) {}
        reference operator*() const { return **it_; }
        pointer operator->() const { return *it_; }
        reference operator[](difference_type n) const { return **(it_ + n); }
        iterator& operator++() { ++it_; return *this; }
        iterator operator++(int) { iterator t = *this; ++it_; return t; }
        iterator& operator--() { --it_; return *this; }
        iterator operator--(int) { iterator t = *this; --it_; return t; }
        iterator& operator+=(difference_type n) { it_ += n; return *this; }
        iterator& operator-=(difference_type n) { it_ -= n; return *this; }
        friend iterator operator+(iterator a, difference_type n) { return a += n; }
        friend iterator operator+(difference_type n, iterator a) { return a += n; }
        friend iterator operator-(iterator a, difference_type n) { return a -= n; }
        friend difference_type operator-(const iterator& a, const iterator& b) { return a.it_ - b.it_; }
        friend bool operator==(const iterator& a, const iterator& b) { return a.it_ == b.it_; }
        friend auto operator<=>(const iterator& a, const iterator& b) { return a.it_ <=> b.it_; }

    private:
        Pointers::const_iterator it_;
    };
    using const_iterator = iterator;

    explicit ShapeList(Pointers pointers) : p_(std::move(pointers)) {}
    std::size_t size() const { return p_.size(); }
    bool empty() const { return p_.empty(); }
    const Shape& operator[](std::size_t i) const { return *p_[i]; }
    const Shape& front() const { return *p_.front(); }
    const Shape& back() const { return *p_.back(); }
    iterator begin() const { return iterator(p_.begin()); }
    iterator end() const { return iterator(p_.end()); }
    friend bool operator==(const ShapeList& a, const ShapeList& b)
    {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
    }

private:
    Pointers p_;
};
static_assert(std::random_access_iterator<ShapeList::iterator>);
