# CMake consumption

## In-tree

```cmake
add_subdirectory(pocketbase-cpp)
target_link_libraries(my_app PRIVATE pocketbase::pocketbase)
```

## Installed package

After `cmake --install`, consume the exported target. The install rules and package config are added in the final project setup; until then, add this repository as a subdirectory or install the static library and public headers manually.

```cmake
find_package(pocketbase REQUIRED)
target_link_libraries(my_app PRIVATE pocketbase::pocketbase)
```

## FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
    pocketbase
    GIT_REPOSITORY https://github.com/koaleygroup/pocketbase-cpp.git
    GIT_TAG master
)
set(POCKETBASE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(POCKETBASE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(pocketbase)

target_link_libraries(my_app PRIVATE pocketbase::pocketbase)
```

Public headers live under `include/pocketbase/`. Include the umbrella header:

```cpp
#include <pocketbase/pocketbase.hpp>
```
