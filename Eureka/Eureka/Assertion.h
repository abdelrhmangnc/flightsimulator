#pragma once
#include <Types.h>
namespace Util
{
    class Assertion
    {
        static void ensure(const bool condition, const char* msg)
        {
            if (!condition)
            {
                throw msg; // Or use std::runtime_error(message);
            }
        }

    };
}
