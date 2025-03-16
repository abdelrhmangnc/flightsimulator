#include <Types.h>
#ifndef _ALLOCATOR_H
#define _ALLOCATOR_H
namespace Memory
{
	class Allocator
	{
	public:
        static const uint64 heap_pool_sz = 10000000U; // 10 Mb
        static Allocator& get()
        {
            static Allocator alloc;
            return alloc;
        }
        const uint64 &idx; // Index pointing to the byte allocated
		template <typename T>
		T* allocate(const uint64 n = 1)
		{
            
            const uint64 i_alloc = find_next_free_place(i_first_free, n * sizeof(T));
            for (uint64 i = i_alloc; i < (i_alloc + n * sizeof(T)); i++)
            {
                free[i] = false;
                memory[i] = 0U;
            }
            update_next_free_place(i_first_free);
            return reinterpret_cast<T*>(&memory[i_alloc]);
		}
        template <typename T>
        void deallocate(const T* start, const uint64 n = 1)
        {
            const uint64 i_start = binary_search(reinterpret_cast<const uint8*>(start));
            const uint64 i_end = i_start + n * sizeof(T);
            if (i_end>=heap_pool_sz)
            {
                throw std::out_of_range("Allocation failed: memory leakage");
            }
            for (uint64 i = i_start; i < i_end; i++)
            {
                free[i] = true;
                memory[i] = 0U;
            }
            update_next_free_place(0U);
        }
        uint64 find_next_free_place(const uint64 i_start, const uint64 n)
        {
            uint64 i_free;
            bool found = false;
            uint64 k = 0;
            uint64 i = i_start;
            while (!found && !overflow)
            {
                if (i >= heap_pool_sz)
                {
                    overflow = true;
                }
                else
                {
                    if (free[i])
                    {
                        k++;
                    }
                    else
                    {
                        k = 0U;
                    }
                    if (k == n)
                    {
                        found = true;
                    }
                }
                i++;
            }
            i_free = i - n;
            return i_free;
        }
        void update_next_free_place(const uint64 start = 0U)
        {
            bool found = false;
            for (uint64 i = start; i < heap_pool_sz&&!found; i++)
            {
                if (free[i])
                {
                    found = true;
                    i_first_free = i;
                }
            }
        }
    private:
        const uint8* heap_start;
        const uint8* heap_end;
        uint8* memory;
        bool free[heap_pool_sz];
        uint64 i_first_free = 0U;
        bool overflow;
        Allocator() :   heap_start(new uint8[heap_pool_sz]),
                        heap_end(heap_start + heap_pool_sz - 1U),
                        memory(const_cast<uint8*>(heap_start)),
                        overflow(false),
                        idx(i_first_free)
        {
            for (uint64 i = 0; i < heap_pool_sz; i++)
            {
                free[i] = true;
                memory[i] = 0U;
            }
        }
        ~Allocator()
        {
            delete[] heap_start;
        }
        uint64 binary_search(const uint8 * address)
        {
            bool found = false;
            bool err = false;
            uint64 i1 = 0;
            uint64 i2 = heap_pool_sz;
            uint64 i = 0;
            while(!found&&!err)
            {
                i = (i1 + i2) / 2;
                if (address > &memory[i])
                {
                    i1 = i+1U;
                }
                else if (address < &memory[i])
                {
                    i2 = i;
                }
                else
                {
                    found = true;
                }
                if (i1 >= i2)
                {
                    throw std::out_of_range("Allocation failed: address to be allocated not found");
                }
            }
            return i;
        }
	};
}
#endif