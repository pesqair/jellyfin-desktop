# Cloudflare Access fork: status and handoff

Goal: let Jellyfin Desktop on macOS (arm64) reach a Jellyfin server that sits behind
Cloudflare Access, by sending an Access **service token** on every request to that server.
User-facing setup is in the README ("Cloudflare Access (this fork)").

## What changed (branch `cloudflare-access`, based on upstream `master` 17a02b7)

| File | Change |
|---|---|
| `src/system/AccessHeaders.{h,cpp}` | New. Reads `cloudflare-access.json` from the global data dir (`Paths::globalDataDir`, on macOS `~/Library/Application Support/Jellyfin Desktop/`). Exposes `appliesTo(url)`, `apply(QNetworkRequest&)`, `mpvHeaderFields(url)`, `createInterceptor(parent)`. Headers go only to the exact configured host over https/wss. |
| `src/main.cpp` | Loads the config and installs a `QWebEngineUrlRequestInterceptor` on the default web profile. |
| `src/system/SystemComponent.cpp` | `AccessHeaders::apply()` on the three server requests (resolve URL, `/System/Info/Public` check, CSP workaround fetch). The GitHub update check is deliberately left alone. |
| `src/player/AlbumArtProvider.cpp` | `AccessHeaders::apply()` on the album art request. |
| `src/player/PlayerComponent.cpp` | Passes `http-header-fields` to mpv per file (in the `loadfile` options, length-prefixed with `%n%` because the value contains a comma). |
| `.github/workflows/build-macos.yml` | `CHECK_FOR_UPDATES=OFF`, so the app doesn't offer upstream builds that lack this change. |

## Verified

- `AccessHeaders.cpp` compiles against Qt 6 (Debian trixie, Qt 6.8) with `-Wall -Wextra`.
- Behaviour exercised in a small harness: host match is exact and case-insensitive; `http://`,
  other hosts and look-alike hosts get nothing; malformed/missing config disables the feature;
  a pasted URL in `"host"` is reduced to its host name.

## NOT verified (start here)

1. **The app has never been built with this patch.** Upstream CI uses Qt 6.11.3; run
   `build-macos` (push to `master` of the fork, or "Run workflow") and fix whatever breaks.
2. **Nothing has been run against a real Access-protected server.** Check, in this order:
   - the connectivity check passes (`/System/Info/Public` returns JSON, not the Access login page);
   - the web UI loads and stays logged in;
   - the WebSocket (`wss://host/socket`) connects. If the interceptor's headers are not applied to
     the WebSocket handshake, it should still pass on the `CF_Authorization` cookie that Access
     sets after the first authenticated request; confirm in the log / dev tools;
   - playback through mpv works, including external subtitles and HLS/transcoded streams
     (mpv must send the headers on every segment request, not just the first);
   - mpv accepts the `%n%`-quoted `http-header-fields` value inside the `loadfile` options string.
3. **Redirects:** the Qt requests use `NoLessSafeRedirectPolicy`. Confirm the custom headers are
   not forwarded if the server ever redirects to a different host.
4. Downloads started from the web UI (`downloadFile` in `native/nativeshell.js`) were not looked at.

## Cloudflare side

Zero Trust → Access → Service Auth → create a service token; then add a policy with action
**Service Auth** that includes that token to the Jellyfin Access application. The client id and
secret go in `cloudflare-access.json` on each Mac (never in the repo or the build).

## Keeping up with upstream

The change is deliberately small and isolated (one new module, five one-to-seven-line hooks),
so `git rebase upstream/master` should rarely conflict.
