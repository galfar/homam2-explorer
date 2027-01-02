# Making a release

1. Set the version in `CMakeLists.txt` and commit it.
2. Push, and wait until the build is green on all systems.
   To try everything but the release itself, start the workflow "Build" by hand on the Actions page.
3. Tag the commit and push the tag: `git tag v0.6.0`, then `git push origin v0.6.0`.
   The tag has to match the version, otherwise the job "Release" fails.
4. The job makes a **draft** on the Releases page. It has the packages, the complete source code and `SHA256SUMS.txt`.
   Nobody else can see it yet.
5. Download the packages from the draft and try them, write what is new, and publish it.

To repeat a draft, delete it and the tag (`git push --delete origin v0.6.0`, `git tag -d v0.6.0`). Never move the tag of a
release that is already published.
