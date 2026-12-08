# Firmware updates over WiFi (OTA)

Code: [`src/ota.h`](../src/ota.h), [`src/ota.cpp`](../src/ota.cpp). The CoreS3 and Core2
partition tables already have two 7.5 MB app slots, so an update is written to the idle
slot and the device only switches to it after the image is fully written and verified.
A failed or interrupted update leaves the running firmware in place.

A parent always starts an update. Nothing installs on its own while a child is playing.

## 1. Upload a file (works today, no setup)

1. On the pet: Settings → parent mode (it joins the saved WiFi and shows its IP).
2. On a phone or laptop on the same WiFi, open `http://<ip>/` (or `http://<network name>.local/`,
   shown on the pet's SETUP screen). Enter the parent PIN.
3. Tap **Upload a firmware file** and pick the app image:
   - local build: `.pio/build/visu/firmware.bin`
   - CI: the `firmware-visu` artifact of the CI run, or the `…-visu-ota.bin` release asset
4. The pet shows a progress bar and restarts into the new firmware.

Use the app image (`firmware.bin`), not the merged `pixel-pets-…-visu.bin`: that one is
for USB flashing at offset 0 and is rejected by the updater.

For development there's also plain USB: `pio run -e visu -t upload`.

## 2. Online updates (optional)

Build with `PIXELPETS_OTA_MANIFEST_URL` set (a repository variable of the same name
feeds the release workflow). At boot, when the pet syncs time over WiFi, it fetches the
manifest; when the manifest's `build` is greater than its own, the parent page shows
**Install update**.

```json
{ "version": "v0.3.0", "build": 42,
  "url": "https://example.com/pixel-pets-v0.3.0-visu-ota.bin",
  "md5": "0123456789abcdef0123456789abcdef" }
```

The release workflow (tag `v*`) writes `ota-<pet>.json` and `…-<pet>-ota.bin` for each
WiFi pet. `build` is the workflow run number, so every release is newer than the last.

**Hosting:** the device downloads without credentials. Release assets of a *private*
repository need a token, so the manifest and .bin must live somewhere public: a public
releases-only repository, GitHub Pages, or any static host. Set the
`PIXELPETS_FIRMWARE_BASE_URL` repository variable to that location so the manifests
point at it.

## Version

`PIXELPETS_VERSION` and `PIXELPETS_BUILD` are baked in at build time (CI sets them; a
local build reports `dev`, build 0). The parent page shows the running version.

## Security model

Fine for a home network, not for anything hostile:

- The parent page asks for the 4-digit parent PIN (see [parent-access.md](parent-access.md)).
  Uploads from a visitor without the PIN are dropped. The page is plain HTTP, so someone
  on the same WiFi who can watch traffic could still copy the session cookie. Parent mode
  turns itself off after 30 minutes without requests.
- HTTPS downloads skip certificate checks (`setInsecure`); the manifest's MD5 only
  catches corrupted downloads, not a tampered manifest.
- The Arduino bootloader has no automatic rollback; a firmware that crashes at boot
  needs a USB reflash.

Next steps if needed: a parent PIN on the page, certificate pinning for the manifest
host, and signed images (ESP-IDF secure boot / signed OTA).
