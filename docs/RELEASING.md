# Releases

A release has the Windows, Debian/Ubuntu, Flatpak and SteamOS packages, built and tested by GitHub
(`.github/workflows/release.yml`, which uses the jobs of klei's `build.yml`).

**When:** after a release of klei1984/max is merged and tested, and when enough of our own changes have come together.

**Number:** `v<klei's release it is based on>-ds<number>`: `v0.7.2-ds1`, `v0.7.2-ds2`, then `v0.8.0-ds3` after klei's 0.8.0 is
merged. The number goes on counting. In the game a release shows as `v0.7.2 Revision ds1`; a network game warns when the
computers have different revisions.

## Making a release

1. Everything is committed and pushed, `changes.md` is up to date, the unit tests pass.
2. Test run (after changes to the build, or once in a while): on GitHub, **Actions > Release > Run workflow**, branch
   `max-updates`. The packages are at the bottom of the finished run (`Release-test`, 7 days). It makes no release.
3. Tag and push the tag:

   ```
   git tag v0.7.2-ds1
   git push origin v0.7.2-ds1
   ```

4. GitHub builds, runs the unit tests and makes a **draft** on the Releases page. Only you see it. Try the Windows package, say
   what is new at the top of the text (`.github/release-notes.md` is the start of it), then **Publish release**.

When a build fails there is no draft. Fix it, commit, push, then move the tag: `git tag -f v0.7.2-ds1` and
`git push -f origin v0.7.2-ds1`. Never move the tag of a published release: the workflow refuses to change its files.

## What the packages do on a player's PC

| Package | Next to klei's version | Settings and saves |
|---|---|---|
| Windows 7z | yes, any folder | in its own folder |
| Windows installer | yes, `M.A.X. Port (davidasheets)` | shared with klei's installed version |
| deb | no, takes its place | shared |
| Flatpak | yes, `io.github.davidasheets.max` | shared |
| SteamOS | yes, any folder | shared |

Our saves (number 1071 and up) are refused by klei's version, ours loads his.

## klei's releases

`.github/workflows/klei-releases.yml` looks once a day whether klei has a release that is not merged into `max-updates` and opens an
issue here. Issues have to be switched on in the settings of the repository. GitHub stops the daily check after 60 days
without a commit and says so by e-mail. Merging is done by hand on a branch of its own, with the tests of `DEV-NOTES.md`.
