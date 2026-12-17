# Releasing

`.github/workflows/release.yml` builds the plugin, tests it, and attaches it to a GitHub release. It never runs on a push.

## Making a release

1. On GitHub, open **Releases › Draft a new release**.
2. Make a new tag for it, such as `v1.0.0`, on the commit to release.
3. Write the release notes, and publish it.

Publishing starts the workflow. When it finishes, the release has:

- **`sai.so`:** the Linux plugin, built on Ubuntu 22.04. It loads on Linux systems with glibc 2.34 or later, and carries its own
  C++ runtime.
- **`sai.dll`:** the Windows plugin, built with MSVC, with its runtime linked in.
- **`SHA256SUMS`:** the checksums of both.

If a build or a test fails, nothing is attached: fix it, and run the workflow again on the same release.

The README's download links point at `releases/latest`, so they always give the newest release's files.

## Trying a build without releasing

**Actions › Build and publish the plugin › Run workflow** builds and tests both plugins and keeps them as the run's artifacts,
without touching any release.
