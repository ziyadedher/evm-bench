# Guillotine

Run the suite with `--runners guillotine`. On Linux x86-64 and macOS arm64 the
entry script downloads the Guillotine v0.1.1 release library and matching C header
and verifies both SHA-256 digests. Setup uses curl, sha256sum (or shasum) and a C++17 compiler.

To benchmark a source build on any supported platform, run
`zig build shared -Doptimize=ReleaseFast` in a Guillotine checkout and set
`GUILLOTINE_ROOT` to its absolute path. This skips the downloads.

The runner deploys the constructor once with Cancun rules, then uses the same VM
handle to simulate each call against the deployed state. Each reported time
covers the native simulation API call, including its state rollback. Dependency
setup, runner compilation, deployment and result disposal are outside the timer.
