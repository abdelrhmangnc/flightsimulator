// Names of common coordinate frames, for contracts written in C++. A frame is identified by its name, so
// components may use others, such as "camera". A name says how the axes point, not where the origin is.
#ifndef GAF_CORE_FRAMES_H
#define GAF_CORE_FRAMES_H

#include <string_view>

namespace GAF::Frames
{

constexpr std::string_view body{"body"}; // x forward, y right, z down
constexpr std::string_view ned{"ned"};   // north, east, down at a reference point
constexpr std::string_view ecef{"ecef"}; // Earth-centered, Earth-fixed

} // namespace GAF::Frames

#endif
