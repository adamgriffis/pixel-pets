# Parent PIN and network name

Code: [`src/parent_access.cpp`](../src/parent_access.cpp) (storage),
[`src/parent_web.cpp`](../src/parent_web.cpp) (login), rules in
[`src/parent_pin_logic.h`](../src/parent_pin_logic.h), tests in `test/test_parent_pin`.

## The PIN

- The first visit to the parent page asks for a new 4-digit PIN. Nothing else on the
  page opens until a PIN is set.
- After that, the page asks for the PIN and stays open for 30 minutes after the last
  request. **Lock this page** at the bottom ends the session at once.
- On the pet, SETUP → PARENT PAGE (turning it on) and WIFI → SET UP / RETRY open a number
  pad. The right PIN opens both controls for 5 minutes. Sound, screen and MY PETS stay open.
- Five wrong tries, on the page or the pad, lock both for 5 minutes. A locked PIN refuses
  even the right digits until the time is up.
- Change the PIN under **Parent PIN and network name** on the parent page.
- **Forgot it?** Connect the pet over USB, open a serial monitor at 115200 baud
  (`pio device monitor`) and type `PIN RESET`. The next visit to the page asks for a new PIN.

The PIN is a lock for curious kids, not a security boundary. It is stored as a salted hash,
but 4 digits can be guessed offline by anyone who reads the flash. The page is plain HTTP.

## Network name

Each pet answers at `http://<name>.local` and opens a `<name>-setup` hotspot for WiFi setup.
The default is the build's name plus the last 4 hex digits of the pet's MAC (for example
`visu-ab0c`), so two pets on one WiFi never share a name. Set your own name on the parent
page: letters, numbers and hyphens, up to 20 characters. It is stored on the pet only, so a
kid's name used here never reaches the repository.
