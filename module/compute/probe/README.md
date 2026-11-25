# GPU device probes

The selector checks for a usable GPU before loading a GPU compute module. These small libraries query the vendor
runtime only; they do not initialize Kokkos or register compute kernels.

| Source | Function | Check |
| --- | --- | --- |
| `cuda.cpp` | `sight_compute_cuda_device_available()` | Query succeeds and finds a device. |
| `hip.cpp` | `sight_compute_hip_device_available()` | Query succeeds and finds a device. |
| `sycl.cpp` | `sight_compute_sycl_device_available()` | GPU enumeration is nonempty; exceptions mean unavailable. |

If a probe fails, the selector leaves the backend module unloaded and can request another selection. Starting a GPU
module directly also checks hardware, but does not get this pre-load check.

The CUDA probe is built with its backend module. HIP and SYCL probes are built by their vendor-compiler child
projects. See [backend selection](../selector/README.md) and [backend build](../cmake/README.md).
