// Format shared by the property log and by replay, so that a log can be replayed.
#ifndef GAF_PROPERTIES_RECORDING_FORMAT_H
#define GAF_PROPERTIES_RECORDING_FORMAT_H

#include <cstddef>
#include <string_view>

namespace GAF
{

constexpr std::string_view recording_header{"time-ns,property,type,unit,value,quality"};
constexpr std::size_t recording_column_count{6U};

} // namespace GAF

#endif
