#pragma once

#include "reflection.hpp"

namespace hello {
struct [[= dds::static_reflection::idl, = dds::static_reflection::final]] Message {
    dds_Long id;
    dds_String text;
};

inline constexpr dds_DomainId_t domain{0};
inline constexpr char topic[]{"StaticReflectionHello"};
inline constexpr int timeout{10};
}
