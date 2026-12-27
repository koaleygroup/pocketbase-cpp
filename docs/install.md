# Installation

## Build from source

```sh
git clone https://github.com/koaleygroup/pocketbase-cpp.git
cd pocketbase-cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix "$HOME/.local"
```

CMake options:

| Option | Default | Purpose |
| --- | --- | --- |
| `POCKETBASE_BUILD_EXAMPLES` | `ON` | Build the sample programs |
| `POCKETBASE_BUILD_TESTS` | `ON` | Build Catch2 unit tests |
| `POCKETBASE_ENABLE_SSL` | `ON` | Enable HTTPS when OpenSSL is found |

If `nlohmann_json` or `httplib` are already available to CMake, they are used. Otherwise they are downloaded with FetchContent.

## HTTPS

`https://` URLs require OpenSSL at configure time. Without OpenSSL the library still builds, but TLS requests fail.

## Verify

```sh
ctest --test-dir build --output-on-failure
```
