// Small named records that survive a restart. Startup and shutdown only: may allocate and block.
#ifndef GAF_HAL_PERSISTENT_STORE_H
#define GAF_HAL_PERSISTENT_STORE_H

#include <GAF/core/Result.h>

#include <string>
#include <string_view>

namespace GAF::HAL
{

// Keys are 1 to 63 lowercase letters, digits, or '-'.
bool is_valid_key(std::string_view key) noexcept;

class Persistent_store
{
public:
    virtual ~Persistent_store() = default;
    Persistent_store(const Persistent_store&) = delete;
    Persistent_store& operator=(const Persistent_store&) = delete;

    // Fails with not_found if nothing was stored, or invalid_argument for a malformed key.
    virtual Result<std::string> load(const std::string& key) = 0;
    // Replaces any earlier record. After a failure the earlier record is still intact.
    virtual Status store(const std::string& key, std::string_view data) = 0;

protected:
    Persistent_store() = default;
};

} // namespace GAF::HAL

#endif
