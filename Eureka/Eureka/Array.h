#include <Types.h>
#include <Tensor.h>
#include <Allocator.h>
#include <Assertion.h>
#pragma once
namespace Base
{
    template <typename T>
    class Array
    {
    public:
        T* v = nullptr;
        Array(const uint64 r, const uint64 c) :
            v(Memory::Allocator::get().allocate<T>(r* c)),
            sz(r* c),
            first(v),
            last(first + sz - 1U),
            rows(r),
            cols(c)
        {
        }
        T& operator()(uint64 i, uint64 j)
        {
            return get(i, j);
        }
        void resize(const uint16 r, const uint16 c)
        {
            if (r*c>(rows*cols))
            {

            }
            rows = r;
            cols = c;
        }
        inline uint64 get_nrows() const
        {
            return rows;
        }
        inline uint64 get_ncols() const
        {
            return cols;
        }
        
        void copy(const Array<T> &m)
        {
            Util::Assertion::ensure(m.get_nrows() == get_nrows() && m.get_ncols() == get_ncols(), "Number of rows and number of columns for both arrays must be the same");
            memcpy(static_cast<void*>(v), static_cast<const void*>(m.v), sz * sizeof(T)); // Correct sizeof(T)
        }
    protected:
        uint64 sz;
        T* first;
        T* last;
        T& get(const uint16 i, const uint16 j)
        {
            if (i >= rows || j >= cols)
            {
                throw std::out_of_range("Index out of bounds");
            }
            return v[i * rows + j];
        }
        void set(const uint16 i, const uint16 j, const T& val)
        {
            get(i, j) = val;
        }
    private:
        uint64 rows;
        uint64 cols;

    };
}