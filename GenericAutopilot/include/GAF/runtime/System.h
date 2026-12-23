// A complete configured system: the main entry point for applications.
#ifndef GAF_RUNTIME_SYSTEM_H
#define GAF_RUNTIME_SYSTEM_H

#include <GAF/diagnostics/Event_queue.h>
#include <GAF/hal/Diagnostic_sink.h>
#include <GAF/logging/Run_log.h>
#include <GAF/runtime/System_state.h>
#include <GAF/scheduler/Execution_engine.h>

#include <memory>

namespace GAF
{

// Must outlive the System.
struct Services
{
    HAL::Time_service& time;
    HAL::Stopwatch& stopwatch;
    HAL::Output_directory* output{nullptr}; // null means that nothing is logged to files
};

// An operation that is not valid in the current state returns invalid_state and changes nothing.
class System
{
public:
    explicit System(const Services& services);
    // Shuts down if that has not been done.
    ~System();
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    // Adds a receiver for diagnostic events, which must outlive the System. Startup only. Without a
    // sink, events stay in the queue until events() is emptied.
    void add_sink(HAL::Diagnostic_sink& sink);

    // Validates the description, then creates and configures everything it names. On failure the
    // report holds every problem found and the system is faulted.
    Status
    configure(const System_description& description, const Component_registry& registry, Configuration_report& report);
    // Initializes the components in execution order. If one fails, all are shut down in reverse order
    // and the system is faulted, whatever the component's fault policy.
    Status initialize();

    // Starts from the initialized state, or continues from the paused state.
    Status start() noexcept;
    // Waits until the next tick is due, then runs it. After an unrecoverable fault, all components are
    // shut down, the system is faulted, and an error is returned.
    Status step() noexcept;
    // Runs a number of ticks, or fewer if a tick fails.
    Status run(std::int64_t ticks) noexcept;
    Status pause() noexcept;
    // Returns a paused system to its initial values, including components that were isolated. Counters
    // and queued events are kept.
    Status reset() noexcept;
    // Valid in every state, and does nothing the second time. Stops the software in an orderly way; it
    // does not put a vehicle in a safe state.
    void shut_down() noexcept;

    // Switches one component on or off while the system runs. Its outputs are invalid while it is off.
    Status enable_component(std::string_view name) noexcept;
    Status disable_component(std::string_view name) noexcept;

    System_state state() const noexcept;
    // Number of the next tick, which is also the number of ticks completed since the last reset.
    std::int64_t tick() const noexcept;
    // How far the schedule has been shifted because ticks finished late.
    Duration slip() const noexcept;
    std::int64_t failed_sink_writes() const noexcept;
    // First failure to write a log file, or ok.
    Status log_status() const noexcept;
    // Number of ticks that start before the configured duration ends. Zero if there is no limit.
    std::int64_t configured_ticks() const noexcept;

    // Null until configured.
    Property_store* properties() noexcept;
    Event_queue* events() noexcept;
    const Component_manager* components() const noexcept;
    const Execution_engine* engine() const noexcept;

private:
    // Created by configure(). Members are destroyed in reverse order, so components go before the
    // properties and events they use.
    struct Parts;

    Status enter(System_state next) noexcept;
    Status reject(System_state requested) noexcept;
    void record_event(Event_code code, Severity severity, std::int64_t detail) noexcept;
    Status create_parts(const System_description& description,
                        const Component_registry& registry,
                        Configuration_report& report);
    void shut_down_components() noexcept;
    Status fail(Status status) noexcept;
    Status wait_for_tick() noexcept;
    void write_framework_properties() noexcept;
    void drain_events() noexcept;
    Status open_log(const System_description& description, const Component_registry& registry);
    void log_tick() noexcept;
    void write_summary() noexcept;
    Time_point now() const noexcept;

    Services services_;
    std::vector<HAL::Diagnostic_sink*> sinks_{};
    std::unique_ptr<Parts> parts_{};
    System_state state_{System_state::created};
    std::int64_t tick_{0};
    // Service time at which the tick with framework time zero would have started.
    Time_point epoch_{};
    Duration slip_{};
    bool just_started_{false}; // no tick has run since start()
    std::int64_t failed_sink_writes_{0};
};

} // namespace GAF

#endif
