A modified version of [klei1984's M.A.X. Port](https://github.com/klei1984/max), not an official release of it. Please report problems with it here, not to klei.

**You need the original M.A.X. game files** (e.g. from GOG or Steam).

| Your system | File |
|---|---|
| Windows, to try it out: unpack it to a folder of its own, settings and saves stay in it | `max-port-@VERSION@-Windows_x86_64.7z` |
| Windows, installer | `max-port-@VERSION@-Windows_x86_64.exe` |
| Debian, Ubuntu | `max-port-@VERSION@-Linux_x86_64.deb` (takes the place of klei's package) |
| Other Linux | `max-port-@VERSION@-Linux_x86_64.flatpak` |
| Steam Deck | `max-port-@VERSION@-SteamOS_x86_64.tar.gz` |

- Windows may warn about an unknown publisher: the files are not signed. The checksums are in `max-port-@VERSION@-SHA256SUMS.txt`.
- It loads saves of klei's version. klei's version does not load saves made with this one.
- The installer, the deb and the flatpak use the same folder for settings and saves as klei's version. Copy that folder first if you go on playing klei's.
- In a network game everybody needs this version.

What is different: [changes.md](https://github.com/davidasheets/max/blob/@TAG@/changes.md), how to play it: [manual](https://github.com/davidasheets/max/blob/@TAG@/docs/MANUAL.md).
