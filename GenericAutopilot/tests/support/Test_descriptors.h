// Component contracts used by configuration tests. No implementation exists for them.
#ifndef GAF_TESTS_TEST_DESCRIPTORS_H
#define GAF_TESTS_TEST_DESCRIPTORS_H

#include <GAF/interfaces/Component_catalog.h>

namespace GAF::Testing
{

inline const Unit unit_m{"m", {{1, 0, 0, 0, 0, 0, 0, 0}}, 1.0, 0.0};
inline const Unit unit_s{"s", {{0, 0, 1, 0, 0, 0, 0, 0}}, 1.0, 0.0};
inline const Unit unit_rad{"rad", {{0, 0, 0, 0, 0, 0, 0, 1}}, 1.0, 0.0};

inline const Port_descriptor source_outputs[]{{"out", Property_type::real64, unit_m, true}};
inline const Component_descriptor source_type{"test.source", {}, {}, Span<const Port_descriptor>{source_outputs}};

inline const Parameter_descriptor filter_parameters[]{
    {"time-constant", Property_type::real64, unit_s, {}, 0.001, 10.0},
    {"limit", Property_type::real64, unit_rad, Property_value{0.5}, 0.0, 3.2},
    {"order", Property_type::int32, {}, Property_value{std::int32_t{1}}, 1.0, 4.0},
};
inline const Port_descriptor filter_inputs[]{{"in", Property_type::real64, unit_m, true},
                                             {"reset", Property_type::boolean, {}, false}};
inline const Port_descriptor filter_outputs[]{{"out", Property_type::real64, unit_m, true}};
inline const Component_descriptor filter_type{"test.filter", Span<const Parameter_descriptor>{filter_parameters},
                                              Span<const Port_descriptor>{filter_inputs},
                                              Span<const Port_descriptor>{filter_outputs}};

inline Component_catalog make_catalog()
{
    Component_catalog catalog{};
    static_cast<void>(catalog.add(source_type));
    static_cast<void>(catalog.add(filter_type));
    return catalog;
}

} // namespace GAF::Testing

#endif
