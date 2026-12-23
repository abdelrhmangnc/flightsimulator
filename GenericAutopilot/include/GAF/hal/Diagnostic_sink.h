// Receives diagnostic events after the components of a tick have run.
#ifndef GAF_HAL_DIAGNOSTIC_SINK_H
#define GAF_HAL_DIAGNOSTIC_SINK_H

#include <GAF/core/Status.h>
#include <GAF/diagnostics/Event.h>

namespace GAF::HAL
{

class Diagnostic_sink
{
public:
    virtual ~Diagnostic_sink() = default;
    Diagnostic_sink(const Diagnostic_sink&) = delete;
    Diagnostic_sink& operator=(const Diagnostic_sink&) = delete;

    virtual Status consume(const Event& event) noexcept = 0;

protected:
    Diagnostic_sink() = default;
};

} // namespace GAF::HAL

#endif
