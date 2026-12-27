# CMake consumption

## In-tree

```cmake
add_subdirectory(pocketbase-cpp)
target_link_libraries(my_app PRIVATE pocketbase::pocketbase)
```

## Installed package

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix /usr/local
```

Then:

```cmake
find_package(pocketbase REQUIRED)
target_link_libraries(my_app PRIVATE pocketbase::pocketbase)
```

The installed package expects `nlohmann_json` and `httplib` to be discoverable by CMake. Installing this project also installs those dependencies when they were fetched during the original build.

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
