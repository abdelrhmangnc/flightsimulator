// Owns the components, their lifecycle state, and the reporting of their faults.
#ifndef GAF_COMPONENTS_COMPONENT_MANAGER_H
#define GAF_COMPONENTS_COMPONENT_MANAGER_H

#include <GAF/components/Component_registry.h>
#include <GAF/components/Component_state.h>
#include <GAF/configuration/System_description.h>
#include <GAF/diagnostics/Event_recorder.h>

#include <vector>

namespace GAF
{

// Components are addressed by their index in System_description::components.
constexpr Component_id component_id_for(const std::size_t index) noexcept
{
    return Component_id{static_cast<std::uint32_t>(index + 1U)}; // 0 is framework_id
}

class Component_manager
{
public:
    // The store and recorder must outlive the manager.
    Component_manager(Property_store& store, Event_recorder& events);
    // Shuts down any component that is not shut down yet, last one first.
    ~Component_manager();
    Component_manager(const Component_manager&) = delete;
    Component_manager& operator=(const Component_manager&) = delete;

    // Creates and configures every component. Startup only. Preconditions: called once, the
    // description has passed validate(), and the store is sealed and holds the framework properties.
    // Every failure is added to the report.
    Status
    configure(const System_description& system, const Component_registry& registry, Configuration_report& report);

    // Each of these checks the current state, calls the component, and updates the state. An operation
    // that is not allowed returns invalid_state and changes nothing. If the component reports an
    // error, it becomes faulted, its outputs become invalid, and component_fault is returned.
    Status initialize(std::size_t index, Time_point now);
    Status enable(std::size_t index, Time_point now) noexcept;
    Status disable(std::size_t index, Time_point now) noexcept;
    Status reset(std::size_t index, Time_point now) noexcept;
    // Also records changes in the quality of the component's inputs before running it.
    Status execute(std::size_t index, const Execution_context& context) noexcept;
    // Does nothing if the component is already shut down.
    void shut_down(std::size_t index, Time_point now) noexcept;

    std::size_t size() const noexcept;
    // The queries below require index < size().
    Component_state state(std::size_t index) const noexcept;
    Component_report report(std::size_t index) const noexcept;
    Fault_policy fault_policy(std::size_t index) const noexcept;
    const std::string& name(std::size_t index) const noexcept;
    Result<std::size_t> find(std::string_view name) const noexcept;

private:
    struct Input_watch
    {
        Property_id property{};
        Duration max_age{};
        bool delayed{false};
        Quality last{Quality::never_written};
    };
    struct Record
    {
        std::string name{};
        std::unique_ptr<Component> component{};
        Component_state state{Component_state::created};
        Component_report report{};
        Fault_policy on_fault{Fault_policy::shut_down_system};
        std::vector<Input_watch> inputs{};
        Output_port<std::uint32_t> status{};
    };

    bool configure_one(const Component_description& description,
                       const Component_registry& registry,
                       std::size_t index,
                       Configuration_report& report);
    Status begin(std::size_t index, Component_operation operation, Time_point now) noexcept;
    Status finish(std::size_t index, Component_operation operation, Status outcome, Time_point now) noexcept;
    void set_state(Record& record, Component_state state, Time_point now) noexcept;
    void watch_inputs(std::size_t index, Time_point now) noexcept;
    void
    record_event(Event_code code, Severity severity, std::size_t index, std::int64_t detail, Time_point now) noexcept;

    Property_store& store_;
    Event_recorder& events_;
    std::vector<Record> records_{};
};

} // namespace GAF

#endif
