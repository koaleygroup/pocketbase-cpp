# PocketBase C++ SDK

Unofficial C++ SDK for the [PocketBase](https://pocketbase.io/docs) Web API.

This library is a blocking C++20 client. It follows the official [JavaScript SDK](https://github.com/pocketbase/js-sdk) method names and request shapes for PocketBase **0.43.x**.

## Installation

Requirements:

- CMake 3.20+
- A C++20 compiler
- OpenSSL (optional, required for `https://`)

```sh
cmake -S . -B build
cmake --build build
cmake --install build --prefix /usr/local
```

The project fetches [cpp-httplib](https://github.com/yhirose/cpp-httplib) and [nlohmann/json](https://github.com/nlohmann/json) when they are not already installed.

See [docs/install.md](docs/install.md) and [docs/cmake.md](docs/cmake.md).

## Getting started

```cpp
#include <pocketbase/pocketbase.hpp>

pocketbase::Client pb("http://127.0.0.1:8090");

auto auth = pb.collection("users").authWithPassword("test@example.com", "123456");

auto page = pb.collection("posts").getList(1, 30, {
    {"filter", pb.filter("status = {:ok}", {{"ok", true}})},
    {"sort", "-created"},
});
```

`pocketbase::PocketBase` is an alias of `pocketbase::Client`.

## API overview

- `send()`, `buildURL()`, `filter()`, `createBatch()`
- `collection(name)` record CRUD, auth, and realtime helpers
- `collections()`, `files()`, `logs()`, `settings()`, `health()`
- `backups()`, `crons()`, `sql()`, `realtime()`
- `admins()` aliases `collection("_superusers")`

Guides:

- [Authentication](docs/auth.md)
- [Files and realtime](docs/files-realtime.md)
- [Superusers](docs/superusers.md)
- [CMake consumption](docs/cmake.md)

## Authentication storage

The default store is in-memory `BaseAuthStore`. Use `FileAuthStore` to persist the token and auth record:

```cpp
auto store = std::make_shared<pocketbase::FileAuthStore>("pb_auth.json");
pocketbase::Client pb("http://127.0.0.1:8090", store);
```

Authorization is sent as the raw token, matching current PocketBase SDKs. A `401` response clears the store unless `autoClearAuthStore(false)` is set.

## Error handling

Failed requests throw `pocketbase::ClientResponseError`:

```cpp
try {
    pb.collection("posts").getOne("missing");
} catch (const pocketbase::ClientResponseError& err) {
    std::cerr << err.status() << " " << err.what() << "\n";
}
```

## Tests and examples

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Set `POCKETBASE_URL` to run the optional live smoke test against a local PocketBase 0.43.3 server.

Examples live in [`examples/`](examples/):

- `example_auth_crud`
- `example_file_upload`
- `example_realtime`
- `example_superuser`

## License

[MIT](LICENSE)
