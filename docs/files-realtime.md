# Files and realtime

## Upload files

Pass a path or an in-memory file object in the record body:

```cpp
pb.collection("posts").create({
    {"title", "Hello"},
    {"document", {{"path", "notes.txt"}}},
});
```

Use `+field` / `field+` to append files and `-field` style modifiers supported by PocketBase when updating.

## File URLs

```cpp
auto record = pb.collection("posts").getOne("RECORD_ID");
auto url = pb.files().getURL(record.data(), record.get<std::string>("document"));
auto token = pb.files().getToken();
```

Protected files need the token query parameter:

```cpp
url += "?token=" + token;
```

## Realtime

Subscribe to a collection or a single record. Callbacks run on the realtime background thread.

```cpp
auto unsubscribe = pb.collection("posts").subscribe("*", [](const pocketbase::RecordSubscription& event) {
    // event.action, event.record
});

pb.collection("posts").subscribe("RECORD_ID", [](const pocketbase::RecordSubscription& event) {
    // record-specific changes
});

unsubscribe();
pb.collection("posts").unsubscribe();
```

`pb.realtime()` exposes the lower-level SSE client, including `isConnected()` and `onDisconnect`.
