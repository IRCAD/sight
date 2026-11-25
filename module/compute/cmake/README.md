# Compute backend build

Threads is host-only and enabled by default. CUDA, HIP, and SYCL are optional and enabled by default; configuration
disables a backend with a warning when its toolkit is unavailable.

## Toolchains and architectures

| Backend | Toolchain | Architecture setting |
| --- | --- | --- |
| CUDA | NVIDIA CUDA Toolkit and `nvcc` | `CMAKE_CUDA_ARCHITECTURES` |
| HIP | ROCm; `hipcc` and Clang (`clang-cl` on Windows) | `CMAKE_HIP_ARCHITECTURES` |
| SYCL | Intel oneAPI; `icpx` (`icx-cl` on Windows) | `SIGHT_COMPUTE_SYCL_KOKKOS_ARCH` |

Set these CMake cache variables with CMake Tools or `-D` configure arguments. Reconfigure after changing them.
Sight passes the selected architecture to the vendor compiler and configures its private Kokkos build accordingly.

CUDA accepts numeric compute capabilities, including CMake's `-real` and `-virtual` suffixes. Sight keeps the full
list for its CUDA targets; Kokkos uses the lowest requested capability as a PTX baseline for runtime JIT. For example,
`120;89;86;80` selects `AMPERE80` for Kokkos. If the setting is unset or `native`, Kokkos probes the visible GPU
during configuration. Set numeric capabilities when configuring without a GPU or when cross-compiling.

HIP requires one `gfx...` architecture. SYCL defaults to `INTEL_GEN` (portable SPIR-V with runtime JIT); select an
Intel architecture such as `INTEL_DG2` for ahead-of-time compilation.

For non-standard toolchain locations, configure `CMAKE_CUDA_COMPILER` and `CUDAToolkit_ROOT` for CUDA;
`SIGHT_COMPUTE_HIP_CXX_COMPILER` and `SIGHT_COMPUTE_HIP_COMPILER` for HIP; or
`SIGHT_COMPUTE_SYCL_CXX_COMPILER` for SYCL. Set `ROCM_PATH` or `HIP_PATH` when ROCm is outside standard locations.

## Build

CUDA and Threads build in the main project. HIP and SYCL compile kernels and private Kokkos runtimes in child CMake
projects with vendor compilers; the backend modules use the main project compiler. Keep compiler runtime, standard
library, architecture, and build type compatible between the child and parent projects. Child projects use Ninja on
Windows.

Build the selected GPU modules with CMake Tools or CMake:

```sh
cmake --build <build-dir> --target module_compute_cuda module_compute_hip module_compute_sycl
```

Child builds run as part of these targets. Backends disabled during configuration are omitted.

## clangd

When `CMAKE_EXPORT_COMPILE_COMMANDS` is enabled, build `sight_compute_clangd` to combine the parent and vendor
compilation databases for compute headers. This editor target is not part of the normal build.

See [adding compute operations](../../../lib/compute/README.md) for registration and generated sources, and
[Kokkos packages](../../../3rd-party/kokkos/README.md) for installed packages.
