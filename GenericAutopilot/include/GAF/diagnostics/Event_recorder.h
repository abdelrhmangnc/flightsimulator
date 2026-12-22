// Where framework code reports diagnostic events.
#ifndef GAF_DIAGNOSTICS_EVENT_RECORDER_H
#define GAF_DIAGNOSTICS_EVENT_RECORDER_H

#include <GAF/diagnostics/Event.h>

namespace GAF
{

class Event_recorder
{
public:
    virtual ~Event_recorder() = default;
    Event_recorder(const Event_recorder&) = delete;
    Event_recorder& operator=(const Event_recorder&) = delete;

    // Must not allocate or block. The recorder assigns the sequence number.
    virtual void record(const Event& event) noexcept = 0;

protected:
    Event_recorder() = default;
};

} // namespace GAF

#endif
