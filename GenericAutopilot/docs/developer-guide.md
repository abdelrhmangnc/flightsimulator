# Developer guide

How to add a component, a vehicle, a controller, or a sensor. The example is a cart on a track, and a
switch that turns on when the cart passes a limit. All of it is in the repository and runs:

    ./build/gcc-release/examples/gaf_run examples/configurations/tutorial.xml

The code blocks below are excerpts from those files, and a test keeps them in step.

## 1. Write a component

A component reads properties, computes, and writes properties. Start with its **contract**: the
parameters and ports that configuration may use. From
[`Position_switch.cpp`](../examples/tutorial/Position_switch.cpp):

<!-- from: examples/tutorial/Position_switch.cpp -->
```cpp
const Parameter_descriptor parameters[]{
    // Without a default, configuration must set it.
    {"on-above", Property_type::real64, Units::meter, {}, -1000.0, 1000.0},
    // Turns off this far below the limit, so that noise near the limit does not make it flicker.
    {"margin", Property_type::real64, Units::meter, Property_value{0.1}, 0.0, 100.0},
};
const Port_descriptor inputs[]{{"position", Property_type::real64, Units::meter, true}};
const Port_descriptor outputs[]{{"is-on", Property_type::boolean, Units::one, true}};
```

The framework checks configuration against the contract, converts units to SI, and fills in defaults.
`configure` then only stores the values and binds **every** port of the contract:

<!-- from: examples/tutorial/Position_switch.cpp -->
```cpp
    Status configure(const Parameter_set& values, Port_binder& ports) override
    {
        // Validation has already checked that both exist and are in range.
        on_above_m_ = values.get<float64>("on-above").value();
        margin_m_ = values.get<float64>("margin").value();
        const Status bound{ports.bind("position", position_)};
        return bound.is_ok() ? ports.bind("is-on", is_on_output_) : bound;
    }
```

`execute` does the work. Look at the quality of an input before using its value:

<!-- from: examples/tutorial/Position_switch.cpp -->
```cpp
    Status execute(const Execution_context& context) noexcept override
    {
        const Sample<float64> position{position_.read(context.now)};
        if (position.quality != Quality::valid)
        {
            // Bad input is not a fault of this component. It passes the problem on.
            is_on_output_.invalidate();
            return Status{};
        }
        const float64 limit_m{is_on_ ? (on_above_m_ - margin_m_) : on_above_m_};
        is_on_ = position.value > limit_m;
        return is_on_output_.write(is_on_, context.now);
    }
```

The remaining functions have nothing to do here, except `reset`, which must restore the state after
`initialize`, so that a second run repeats the first.

### Rules for components

- After `initialize`, do not allocate memory, block, throw, or read files.
- Take the time from `context`, never from a clock. This keeps runs repeatable.
- Return an error only if the component itself cannot do its job. The framework then marks its outputs
  invalid and applies its `on-fault` policy. For reduced quality, report `Health::degraded` instead.
- Always return or handle the `Status` of a call. The compiler warns if you forget.
- Get services such as a byte channel through the constructor. `demo.sender` in
  [`Demo_components.cpp`](../src/demo/Demo_components.cpp) is an example.

## 2. Register it

<!-- from: examples/tutorial/Position_switch.cpp -->
```cpp
    return registry.add({"tutorial.position-switch", Span<const Parameter_descriptor>{parameters},
                         Span<const Port_descriptor>{inputs}, Span<const Port_descriptor>{outputs}},
                        [] { return std::make_unique<Position_switch>(); });
```

Call the registration function where the application is put together, which is
`register_components` in [`Demo_application.cpp`](../examples/Demo_application.cpp). No framework file
changes. `gaf_run --list-components` then shows the new type.

## 3. Configure it

Define a property for each value, then connect ports to properties. From
[`components.xml`](../examples/configurations/tutorial/components.xml):

<!-- from: examples/configurations/tutorial/components.xml -->
```xml
  <component id="switch" type="tutorial.position-switch" rate-hz="50">
    <parameter name="on-above" value="2" unit="m"/>
    <parameter name="margin" value="0.5" unit="m"/>
    <input port="position" property="/cart/position" max-age-ms="100"/>
    <output port="is-on" property="/switch/is-on"/>
  </component>
```

- Execution order follows from the connections, so the order in the file rarely matters.
- **Set `max-age-ms` on every input that must be fresh.** Without it, a value whose source has stopped
  looks valid forever.
- If components form a loop, mark one input `delayed="true"`. [`rover`](../examples/configurations/rover/components.xml)
  shows this.

Mistakes are reported with file and line before anything runs. The
[configuration reference](configuration-reference.md) lists the rules.

## 4. Test it

Build a small system in code, feed it, and check what comes out. Properties with
`Access::external_write` let the test play the part of the other components. From
[`Tutorial_tests.cpp`](../tests/integration/Tutorial_tests.cpp):

<!-- from: tests/integration/Tutorial_tests.cpp -->
```cpp
TEST_F(Position_switch_test, SwitchesWithAMargin)
{
    EXPECT_FALSE(is_on_at(1.9));
    EXPECT_TRUE(is_on_at(2.1));
    EXPECT_TRUE(is_on_at(1.6)); // below the limit, but within the margin
    EXPECT_FALSE(is_on_at(1.4));
    EXPECT_FALSE(is_on_at(1.6));
}
```

Also test bad input, and that a second run after `reset` equals the first.

## Vehicles, controllers, and sensors

These need no ports or descriptors of their own. They work on lists of named numeric **channels**, and a
host component connects the channels to properties. A channel can also be a vector or an attitude: set the type
in its descriptor, and for a vector the coordinate frame, and use three or four places in the list, as
[`Jsbsim_vehicle.cpp`](../src/jsbsim/Jsbsim_vehicle.cpp) does.

| To add | Implement | Register with |
|---|---|---|
| Simulated vehicle, or a bridge to a simulator | [`Vehicle_adapter`](../include/GAF/interfaces/Vehicle_adapter.h) | `register_vehicle` |
| Controller | [`Controller`](../include/GAF/interfaces/Controller.h) | `register_controller` |
| Sensor or data source | [`HAL::Sensor_provider`](../include/GAF/hal/Sensor_provider.h) | `register_sensor` |

The cart, from [`Cart.cpp`](../examples/tutorial/Cart.cpp):

<!-- from: examples/tutorial/Cart.cpp -->
```cpp
constexpr HAL::Channel_descriptor cart_demands[]{{"throttle", Units::one, -1.0, 1.0}};
constexpr HAL::Channel_descriptor cart_states[]{{"position", Units::meter, -track_end_m, track_end_m}};
...
    Status step(const Time_point /*now*/,
                const Duration step,
                const Span<const Sample<float64>> demands,
                const Span<float64> states) noexcept override
    {
        constexpr float64 ns_per_s{1.0e9};
        // Without a valid demand the cart stands still.
        const float64 throttle{(demands[0U].quality == Quality::valid) ? demands[0U].value : 0.0};
...
        states[0U] = position_m_;
        return Status{};
    }
...
    return register_vehicle(registry, "tutorial.cart", [] { return std::make_unique<Cart>(); });
```

Demands and states come in the order of the lists. A demand outside its range arrives as invalid. A
state outside its range is a fault, so keep states within the limits you declare.

A sensor gives each sample the time at which it was **measured**, not the time of the call. Otherwise a
frozen sensor cannot be noticed.

Keep to the project's scope: controllers here are mocks or teaching examples for simulated vehicles
(D19), and nothing may command a real actuator. [`Hold_controllers.cpp`](../src/simulation/Hold_controllers.cpp) is
a short example of a controller.

## Where new code goes

| Code | Place |
|---|---|
| Your own components for an application | Beside the application, as in [`examples/tutorial`](../examples/tutorial) |
| A platform implementation of a HAL interface | A new directory like [`src/desktop`](../src/desktop) |
| A new layer | Also add it to [`check_conventions.py`](../tools/check_conventions.py) and [architecture.md](architecture.md) |

Then run the checks listed in [`CLAUDE.md`](../CLAUDE.md). If results of the example systems change,
`regression_baselines` fails; see [verification.md](verification.md) before updating the stored results.

## When a run does not do what you expect

1. `events.csv` shows faults and inputs that became stale or invalid, with component and time.
2. `configuration.txt` shows the settings that were really used, including defaults, and the execution order.
3. `properties.csv` shows recorded values. Add `<record>` lines for the ones you need.

[logging.md](logging.md) explains the files.
