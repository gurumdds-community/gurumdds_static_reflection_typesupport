# GurumDDS C++26 Static Reflection TypeSupport (Without IDL Code Generation)

Build GurumDDS TypeSupport from annotated C++ structs using C++26 static reflection. The header reads field types and annotations at compile time and builds the metadata that GurumDDS uses to serialize the original struct. The same sample type works with the GurumDDS C API and the PSM C++ API. The examples build directly from C++ source without an IDL generation step.

```cpp
#include "reflection.hpp"

namespace reflect = dds::static_reflection;

struct [[= reflect::idl, = reflect::final]] Message {
    dds_Long id;
    dds_String text;
};
```

For the C API, call `reflect::type_support<Message>{}.handle()` and pass the returned `dds_TypeSupport*` to `dds_TypeSupport_register_type()`. For PSM C++, include `<gurumdds/dds.hpp>` and construct a `dds::topic::Topic<Message>`. The header supplies GurumDDS topic traits automatically for structs marked with `[[= reflect::idl]]`.

## Requirements

- GCC 16 or newer with C++26 reflection support (`-freflection`).
- CMake 3.30 or newer and a build tool such as Ninja.
- GurumDDS C headers and the `gurumdds` library.
- GurumDDS PSM C++ headers and the `gurumdds_psm_cxx` library for the PSM C++ examples.

## Build and run

From the repository root, build all four example executables.

```sh
cmake -S . -B build-examples -G Ninja
cmake --build build-examples
```

Start a subscriber in one terminal and a publisher in another.

| API | Subscriber | Publisher |
| --- | --- | --- |
| C API | `./build-examples/example/example_c_subscriber` | `./build-examples/example/example_c_publisher` |
| PSM C++ | `./build-examples/example/example_cpp_subscriber` | `./build-examples/example/example_cpp_publisher` |

Both pairs use the [same message type](example/hello.hpp), domain `0`, and topic `StaticReflectionHello`. You can pair either publisher with either subscriber to try interoperability. Each publisher sends one sample after a subscriber matches, and each subscriber exits after receiving a valid sample.

To use the header from another CMake project, add this repository with `add_subdirectory()` and link the `gurumdds_static_reflection` interface target. Link `gurumdds_psm_cxx` as well if your application uses PSM C++. Set `GURUMDDS_BUILD_EXAMPLES=OFF` to configure the project without building the examples.

## Supported type features

- Primitive fields, nested structs, fixed-size arrays, and 32-bit enums.
- Bounded strings and sequences, with `reflect::bound{N}` for fields and an optional bound on `TYPEDEF` declarations.
- Member IDs, keys, optional and external fields, and final, appendable, and mutable extensibility.
- Discriminated unions using `reflect::variant`, `reflect::when`, and `reflect::fallback`.
- DDS struct inheritance using an inline base struct as the first member, annotated with `reflect::base`.
- Named aliases using `TYPEDEF`.

Use `[[= reflect::idl]]` on user-defined DDS structs, including nested structs and base structs. Sample fields use GurumDDS-compatible storage, such as `dds_String` for strings and `reflect::sequence<T>` for sequences. GurumDDS rejects array-valued sequence elements, including sequences of aliases for arrays. Recursive types and schema evolution are pending.

The [`idl/`](idl/) directory contains reference IDL and GurumIDL-generated code for comparing type mappings and metadata.

## License

[Apache License 2.0](LICENSE).
