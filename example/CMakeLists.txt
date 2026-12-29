find_package(Threads REQUIRED)

foreach(role IN ITEMS publisher subscriber)
    add_executable(example_c_${role} c/${role}.cpp)
    target_link_libraries(example_c_${role} PRIVATE gurumdds_static_reflection Threads::Threads)
    set_target_properties(example_c_${role} PROPERTIES CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
endforeach()

find_path(GURUMDDS_PSM_INCLUDE_DIR NAMES gurumdds/dds.hpp HINTS "${GURUMDDS_INCLUDE_DIR}" REQUIRED)
find_library(GURUMDDS_PSM_CXX_LIBRARY NAMES gurumdds_psm_cxx REQUIRED)

foreach(role IN ITEMS publisher subscriber)
    add_executable(example_cpp_${role} cpp/${role}.cpp)
    target_include_directories(example_cpp_${role} PRIVATE "${GURUMDDS_PSM_INCLUDE_DIR}")
    target_link_libraries(example_cpp_${role} PRIVATE
        "${GURUMDDS_PSM_CXX_LIBRARY}" gurumdds_static_reflection Threads::Threads)
    set_target_properties(example_cpp_${role} PROPERTIES CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES OFF)
endforeach()
