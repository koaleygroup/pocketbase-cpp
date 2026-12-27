# Superusers

PocketBase 0.23+ replaced `/api/admins` with the `_superusers` auth collection.

```cpp
pb::PocketBase app("http://127.0.0.1:8090");
app.collection("_superusers").authWithPassword("admin@example.com", "123456");
```

`app.admins()` is a deprecated alias for `collection("_superusers")`.

After authenticating as a superuser you can manage collections, settings, logs, backups, crons, and SQL:

```cpp
auto collections = app.collections().getFullList();
app.collections().truncate("posts");
app.settings().getAll();
app.logs().getList();
app.backups().create("nightly");
app.crons().getFullList();
app.sql().run("SELECT id FROM posts");
```

Impersonate a regular auth record with a new client:

```cpp
auto impersonated = app.collection("users").impersonate("USER_ID", 3600);
```
