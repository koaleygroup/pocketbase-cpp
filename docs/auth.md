# Authentication

## Password auth

```cpp
pocketbase::Client pb("http://127.0.0.1:8090");
auto auth = pb.collection("users").authWithPassword("test@example.com", "123456");
```

On success the client stores the token and auth record. Later requests send `Authorization: <token>`.

## Refresh, verification, and password reset

```cpp
pb.collection("users").authRefresh();
pb.collection("users").requestVerification("test@example.com");
pb.collection("users").confirmVerification(token);
pb.collection("users").requestPasswordReset("test@example.com");
pb.collection("users").confirmPasswordReset(token, "new-password", "new-password");
```

## OTP

```cpp
auto otp = pb.collection("users").requestOTP("test@example.com");
pb.collection("users").authWithOTP(otp.otp_id, "otp-password");
```

## OAuth2

Use the manual code flow when your app already has the provider callback:

```cpp
pb.collection("users").authWithOAuth2Code(
    "google", code, code_verifier, redirect_url);
```

The all-in-one helper opens a one-off realtime subscription and waits for the PocketBase OAuth2 redirect. Pass a callback that opens the generated URL:

```cpp
pb.collection("users").authWithOAuth2("google", [](const std::string& url) {
    // open `url` in a browser
});
```

Configure `https://your-domain/api/oauth2-redirect` as the provider redirect URL.

## Persistent auth

```cpp
auto store = std::make_shared<pocketbase::FileAuthStore>("pb_auth.json");
pocketbase::Client pb("http://127.0.0.1:8090", store);
```

`loadFromCookie()` and `exportToCookie()` are available on the auth store for cookie-based apps.
