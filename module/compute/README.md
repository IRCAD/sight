# Compute backends

The `compute` library manages backend runtimes and dispatches operations to backend modules. Operation APIs, such as
`compute_image`, live in separate libraries. The CPU reference backend is always available; Threads, CUDA, HIP, and
SYCL are optional.

Automatic dispatch prefers an active GPU backend, then Threads, then the CPU reference backend. A `cpu` selection
uses Threads when it is active and implements the requested operation. Applications can select a backend at startup
with the optional [`selector` service](./__/README.md). GPU device checks are described in
[GPU probes](./probe/README.md).

## Operation registration

The operation inventory in `lib/compute/` drives generated backend registrations, plugin manifests, and test
wrappers. CMake writes these files into the build tree. Sight stages each module's generated `plugin.xml` for runtime
discovery. The CPU backend declares the shared operation extension point and its implementations; other backend modules
declare their implementations.

See [adding compute operations](../../lib/compute/README.md) for the in-tree and external-project workflows.

## Build and configuration

- [Backend build](./cmake/README.md): toolchains, architecture settings, and build targets.
- [Kokkos packages](../../3rd-party/kokkos/README.md): private builds and installed packages.
