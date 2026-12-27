# Superusers

PocketBase 0.23+ replaced `/api/admins` with the `_superusers` auth collection.

```cpp
pocketbase::Client pb("http://127.0.0.1:8090");
pb.collection("_superusers").authWithPassword("admin@example.com", "123456");
```

`pb.admins()` is a deprecated alias for `collection("_superusers")`.

After authenticating as a superuser you can manage collections, settings, logs, backups, crons, and SQL:

```cpp
auto collections = pb.collections().getFullList();
pb.collections().truncate("posts");
pb.settings().getAll();
pb.logs().getList();
pb.backups().create("nightly");
pb.crons().getFullList();
pb.sql().run("SELECT id FROM posts");
```

Impersonate a regular auth record with a new client:

```cpp
auto impersonated = pb.collection("users").impersonate("USER_ID", 3600);
```
