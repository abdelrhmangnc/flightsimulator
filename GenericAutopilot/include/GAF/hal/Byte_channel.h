// Non-blocking communication without any protocol.
#ifndef GAF_HAL_BYTE_CHANNEL_H
#define GAF_HAL_BYTE_CHANNEL_H

#include <GAF/core/Result.h>
#include <GAF/core/Span.h>

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace GAF::HAL
{

class Byte_channel
{
public:
    virtual ~Byte_channel() = default;
    Byte_channel(const Byte_channel&) = delete;
    Byte_channel& operator=(const Byte_channel&) = delete;

    // Accepts all of the bytes, or none of them and returns capacity_exceeded.
    virtual Status try_send(Span<const char> bytes) noexcept = 0;
    // Number of bytes placed in the buffer. Zero if nothing has arrived, which is not an error.
    virtual Result<std::size_t> try_receive(Span<char> buffer) noexcept = 0;

protected:
    Byte_channel() = default;
};

// Channels by the id given in configuration.
using Byte_channels = std::map<std::string, std::unique_ptr<Byte_channel>, std::less<>>;

} // namespace GAF::HAL

#endif
