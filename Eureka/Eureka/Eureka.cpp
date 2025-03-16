// Eureka.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <Matrix.h>

//template <typename T>
//struct Type_is
//{
//    typedef T Type;
//};
//template <typename T, typename TREF>
//struct Type_assert
//{
//    typedef T Type;
//    Type_assert()
//    {
//        if !(typeid(T) == typeid(TREF))
//        {
//            throw std::invalid_argument("Invalid type");
//        }
//    }
//};

int main()
{
    Memory::Allocator &alloc = Memory::Allocator::get();
    float * x = alloc.allocate<float>(10);
    alloc.allocate<float>(1);
    alloc.deallocate(x,1);
    //Eureka::Matrix<f64> mat(4, 5);
}
