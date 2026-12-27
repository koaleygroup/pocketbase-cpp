# Files and realtime

## Upload files

Pass a path or an in-memory file object in the record body:

```cpp
app.collection("posts").create({
    {"title", "Hello"},
    {"document", {{"path", "notes.txt"}}},
});
```

Use `+field` / `field+` to append files and `-field` style modifiers supported by PocketBase when updating.

## File URLs

```cpp
auto record = app.collection("posts").getOne("RECORD_ID");
auto url = app.files().getURL(record.data(), record.get<std::string>("document"));
auto token = app.files().getToken();
```

Protected files need the token query parameter:

```cpp
url += "?token=" + token;
```

## Realtime

Subscribe to a collection or a single record. Callbacks run on the realtime background thread.

```cpp
auto unsubscribe = app.collection("posts").subscribe("*", [](const pb::RecordSubscription& event) {
    // event.action, event.record
});

app.collection("posts").subscribe("RECORD_ID", [](const pb::RecordSubscription& event) {
    // record-specific changes
});

unsubscribe();
app.collection("posts").unsubscribe();
```

`app.realtime()` exposes the lower-level SSE client, including `isConnected()` and `onDisconnect`.
