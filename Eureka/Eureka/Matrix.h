#include <Types.h>
#include <Tensor.h>
#include <Allocator.h>
#pragma once
namespace Eureka
{
    template <typename T>
    class Matrix : Base::Tensor<T>
    {
    public:
        T* v = nullptr;
        Matrix(const uint64 r, const uint64 c) :
            v(Memory::Allocator::get().allocate<T>(r* c)),
            sz(r* c),
            first(v),
            last(first + sz - 1U),
            rows(r),
            cols(c)
        {
            zeros();
        }
        void zeros()
        {
            for (uint64 i = 0; i < sz; i++)
            {
                v[i] = this->zero;
            }
        }
        void ones()
        {
            for (uint64 i = 0; i < sz; i++)
            {
                v[i] = this->one;
            }
        }
        void eye()
        {
            zeros();
            for (uint64 i = 0; i < sz; i++)
            {
                set(i,i,this->one);
            }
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
    private:
        uint64 sz;
        uint64 rows;
        uint64 cols;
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
    };
}