# Kokkos packages

Sight builds a private Kokkos runtime for each enabled backend. Threads and CUDA build in the main project; HIP and
SYCL use child projects with their vendor compilers. This keeps backend compiler settings and runtimes isolated.
See [backend build settings](../../module/compute/cmake/README.md).

## Use installed packages

Sight installs enabled backends below `${CMAKE_INSTALL_LIBDIR}/sight/kokkos/<backend>`. Use the namespaced target for
each backend:

```cmake
find_package(KokkosBackends CONFIG REQUIRED COMPONENTS cuda)
target_link_libraries(filter_cuda PRIVATE Kokkos::cuda::kokkos)
```

Available components are `threads`, `cuda`, `hip`, and `sycl`. The package provides headers, libraries, and compile
options; consumers must compile each target with a compatible backend toolchain and architecture. On Windows,
runtime DLLs are staged beside the backend modules.

External compute operations should use the installed Sight helpers and Kokkos packages rather than build another
runtime. See [adding compute operations](../../lib/compute/README.md#external-projects).
