// Startup and serial port of an STM32F4, without ST's libraries. The chip keeps the 16 MHz internal clock that it
// starts with, so the program does not depend on the crystal of the board.
//
// Deviation DEV-19 (AV Rules 47, 182, 209): registers are fixed addresses, and the C library sets names and types.
//
// Output: USART2 on pin PA2, 115200 baud, 8N1. NUCLEO-64 boards connect it to their USB port.
#include <Board.h>

#include <array>
#include <cerrno>
#include <cstdint>
#include <sys/types.h>

extern "C"
{
    // From the linker script.
    extern std::uint32_t data_start;
    extern std::uint32_t data_end;
    extern const std::uint32_t data_source;
    extern std::uint32_t bss_start;
    extern std::uint32_t bss_end;
    extern char heap_start;
    extern char heap_end;
    extern std::uint32_t stack_top;

    void __libc_init_array();
    [[noreturn]] void reset_handler();
}

namespace
{

constexpr std::uint32_t clock_hz{16'000'000U};
constexpr std::uint32_t baud_rate{115'200U};
constexpr std::uint32_t cycles_per_microsecond{clock_hz / 1'000'000U};
constexpr std::uint32_t cycles_per_millisecond{clock_hz / 1'000U};

using Register = volatile std::uint32_t;

Register& at(const std::uint32_t address) noexcept
{
    return *reinterpret_cast<Register*>(address);
}

// Addresses and bits from ST's reference manual RM0390 and Arm's Cortex-M4 manual.
constexpr std::uint32_t rcc_ahb1enr{0x4002'3830U};
constexpr std::uint32_t rcc_apb1enr{0x4002'3840U};
constexpr std::uint32_t gpioa_moder{0x4002'0000U};
constexpr std::uint32_t gpioa_afrl{0x4002'0020U};
constexpr std::uint32_t usart2_sr{0x4000'4400U};
constexpr std::uint32_t usart2_dr{0x4000'4404U};
constexpr std::uint32_t usart2_brr{0x4000'4408U};
constexpr std::uint32_t usart2_cr1{0x4000'440CU};
constexpr std::uint32_t systick_control{0xE000'E010U};
constexpr std::uint32_t systick_reload{0xE000'E014U};
constexpr std::uint32_t systick_value{0xE000'E018U};
constexpr std::uint32_t coprocessor_access{0xE000'ED88U};

volatile std::uint32_t milliseconds{0U}; // wraps after 49 days

void start_hardware() noexcept
{
    at(rcc_ahb1enr) = at(rcc_ahb1enr) | 1U;          // GPIOA
    at(rcc_apb1enr) = at(rcc_apb1enr) | (1U << 17U); // USART2
    const std::uint32_t enabled{at(rcc_apb1enr)};    // reading gives the clocks time to start
    static_cast<void>(enabled);
    at(gpioa_afrl) = (at(gpioa_afrl) & ~(0xFU << 8U)) | (7U << 8U);
    at(gpioa_moder) = (at(gpioa_moder) & ~(3U << 4U)) | (2U << 4U); // PA2 belongs to USART2
    at(usart2_brr) = (clock_hz + (baud_rate / 2U)) / baud_rate;
    at(usart2_cr1) = (1U << 13U) | (1U << 3U); // enable, transmit
    at(systick_reload) = cycles_per_millisecond - 1U;
    at(systick_value) = 0U;
    at(systick_control) = 7U; // processor clock, interrupt, enable
}

void count_millisecond()
{
    milliseconds = milliseconds + 1U;
}

[[noreturn]] void halt()
{
    for (;;)
    {
        __asm volatile("wfi"); // sleep until the next interrupt
    }
}

[[noreturn]] void report_fault()
{
    constexpr char message[]{"\n# stopped: processor fault\n"};
    gaf_board_write(message, sizeof(message) - 1U);
    halt();
}

struct Vector_table
{
    std::uint32_t* stack;
    std::array<void (*)(), 15> handlers;
};

// Entries 1 to 15. No interrupt of a peripheral is enabled, so the table ends there.
[[gnu::section(".vectors"), gnu::used]] const Vector_table vectors{
    &stack_top,
    {reset_handler, report_fault, report_fault, report_fault, report_fault, report_fault, nullptr, nullptr, nullptr,
     nullptr, report_fault, report_fault, nullptr, report_fault, count_millisecond}};

} // namespace

extern "C"
{

    void reset_handler()
    {
        // The compiler uses the floating-point unit, so it must be on before anything else.
        at(coprocessor_access) = at(coprocessor_access) | (0xFU << 20U);
        __asm volatile("dsb\nisb");
        const std::uint32_t* source{&data_source};
        for (std::uint32_t* target{&data_start}; target != &data_end; ++target)
        {
            *target = *source;
            ++source;
        }
        for (std::uint32_t* target{&bss_start}; target != &bss_end; ++target)
        {
            *target = 0U;
        }
        __libc_init_array();
        start_hardware();
        static_cast<void>(gaf_run_simulation());
        halt();
    }

    std::uint64_t gaf_board_microseconds()
    {
        std::uint32_t before{0U};
        std::uint32_t cycles{0U};
        do // again if a millisecond ended in between
        {
            before = milliseconds;
            cycles = (cycles_per_millisecond - 1U) - at(systick_value);
        } while (before != milliseconds);
        return (std::uint64_t{before} * 1000U) + (cycles / cycles_per_microsecond);
    }

    void gaf_board_write(const char* const text, const std::size_t length)
    {
        for (std::size_t i{0U}; i < length; ++i)
        {
            while ((at(usart2_sr) & (1U << 7U)) == 0U)
            {
                // The previous character is still waiting.
            }
            at(usart2_dr) = static_cast<std::uint8_t>(text[i]);
        }
    }

    // ---- What the C library needs ----

    void* _sbrk(const std::ptrdiff_t increment)
    {
        static char* end{&heap_start};
        const std::uintptr_t limit{reinterpret_cast<std::uintptr_t>(&heap_end)};
        if (increment > static_cast<std::ptrdiff_t>(limit - reinterpret_cast<std::uintptr_t>(end)))
        {
            errno = ENOMEM;
            return reinterpret_cast<void*>(-1);
        }
        char* const previous{end};
        end += increment;
        return previous;
    }

    [[noreturn]] void _exit(int)
    {
        halt();
    }

    int _kill(int, int)
    {
        errno = EINVAL;
        return -1;
    }

    int _getpid()
    {
        return 1;
    }

    int _write(int, const char* const text, const int length)
    {
        gaf_board_write(text, static_cast<std::size_t>(length));
        return length;
    }

    int _read(int, char*, int)
    {
        return 0;
    }

    int _close(int)
    {
        return -1;
    }

    int _lseek(int, int, int)
    {
        return 0;
    }

    int _isatty(int)
    {
        return 1;
    }

    int _fstat(int, void*)
    {
        return -1;
    }

    void _init()
    {
    }
    void _fini()
    {
    }
}
