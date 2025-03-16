#include <Matrix.h>
#pragma once
namespace Eureka
{
    template <typename T>
    class Column_vector : Matrix<T>
    {
    public:
        Vector(const uint64 n) : Eureka::Matrix<T>(n,1U)
        {
            zeros();
        }
    };
}