# Compute operations

The `compute` library dispatches typed operations to backend providers. Operation APIs live in separate libraries,
such as `compute_image`; consumers link only the APIs they use. Implementations can provide a CPU reference, a
Threads implementation, or a Kokkos backend.

## Add an in-tree operation

### 1. Define the API

In the operation library, define a backend-neutral `operation_provider` subclass and a public wrapper that resolves
the provider with `extension::get_kernel<Provider>()` and forwards the call. Export the provider interface with the
library's export macro, especially on Windows. Keep common argument validation in the wrapper.

`get_kernel()` requires an active runtime and a matching implementation. It throws `std::logic_error` if either is
unavailable. The provider's `classname()` is the runtime key used by declarations and dispatch.

### 2. Register the operation

Register the qualified operation name in its library's `CMakeLists.txt`:

```cmake
sight_compute_register_operation(sight::compute::mesh::median)
```

Use the `sight::compute::<folder>::<name>` naming convention and keep operation names unique. For a new top-level
folder under `lib/compute/`, add its `CMakeLists.txt` to `lib/compute/CMakeLists.txt`.

### 3. Add a CPU reference provider

Implement a provider in a backend module, register its factory with `SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY`, and
declare it in that module's `rc/plugin.xml`:

```xml
<plugin id="example::module::compute::cpu" library="true">
    <requirement id="sight::module::compute" />
    <extension implements="sight::compute::extension::operation">
        <class>example::module::compute::cpu::median</class>
        <type>sight::compute::mesh::median_provider</type>
        <backend>cpu</backend>
    </extension>
</plugin>
```

Add the backend module to the application's CMake dependencies so its descriptor is included in the profile. Dispatch
starts the owning module on demand. A `library="true"` module still needs a plugin class registered with
`SIGHT_REGISTER_PLUGIN`.

The compute module owns the `sight::compute::extension::operation` point; backend modules declare implementations
through it. Declarations are parsed on first dispatch. If modules are added or enabled later, call
`sight::compute::extension::kernel::parse_plugin_infos()` to refresh the registry. Conflicting declarations throw
without replacing the existing registry. Backend IDs are `cpu`, `threads`, `cuda`, `hip`, and `sycl`; duplicate
operation/backend declarations are invalid unless their runtime qualifiers differ.

### 4. Add a Kokkos implementation

Keep the operation API and CPU reference independent of Kokkos. In-tree CMake generates provider registrations,
implementation declarations, and test wrappers from the operation inventory. Register the Kokkos kernel with
`sight_compute_register_kokkos_kernel(NAME ...)`; do not add per-operation entries to backend CMake files or
`plugin.xml` files.

Place the adapter beside the kernel at
`compute/<operation-folder>/parallel/<name>.hxx`. The adapter maps operation arguments to the kernel;
`<compute/__/host_device_buffer.hxx>` provides typed host/device buffers with input, output, and in/out roles.
Define compile-time dispatch types in the adapter and report runtime support in `supports_type()`. Add `FLOAT64`
only when the adapter supports it; SYCL adapters can specify support separately with `SYCL_ADAPTER_ARGUMENTS`.

Add the kernel test body at `compute/<operation-folder>/test/kernels/<name>.hpp`. Keep generated files in the build
tree.

### 5. Expose an operation as a filter (optional)

To make an operation application-configurable, implement a `sight::service::filter` and register it with the standard
`sight::service::extension::factory` in the module's `plugin.xml`. The filter can call the typed operation API from
`updating()`. A filter that implements its algorithm directly does not need a compute provider.

## Runtime contract

An application must activate the required backend before dispatch. Installing a module, finding its XML declaration,
or constructing a kernel does not activate a runtime. Explicit backend selection does not fall back when an
implementation is missing.

Automatic dispatch considers active backends with a matching implementation in CUDA, SYCL, HIP, Threads, then CPU
order. A `cpu` selection uses Threads when Threads is active and implements that operation. Scalar support can vary
by backend or runtime variant; document it in the public contract and keep each provider's dispatch behavior
consistent.

Acquire a runtime-use guard at the start of each Kokkos operation method, before creating execution spaces or buffers:

```cpp
const auto runtime_use = acquire_runtime_use();
```

Keep it alive through Kokkos work and temporary-buffer destruction. Providers share the runtime initialized by Sight;
they must not initialize or finalize Kokkos. Shutdown rejects new guarded calls, waits for in-flight calls, then
fences and finalizes the runtime. Do not call a retained provider after its backend stops. Each dispatch constructs a
fresh kernel, and providers must not retain caller-owned pointers or locks.

## Image operation contract

Image operation wrappers accept `data::image` references, not buffers or lock wrappers. Acquire Sight's usual locks
before passing the referenced images. Providers borrow these references for the call and must not retain them.

Input dimensions must be canonical, and their checked byte count must match the backing storage. Empty images do not
run a kernel.

The input defines pixel type, dimensions, and component count; the output pixel descriptor is set to match. The caller
is responsible for other metadata and signals. Detach an output from shared images before changing its pixel
descriptor. Kokkos adapters use temporary host-backed images and transfer data on each call; persistent device
residency is not available.

## External projects

External projects can add operations for the existing backend IDs. Use Sight's installed CMake helpers and packages;
do not build another Kokkos runtime.

### Register an operation

Include the installed helpers, create an operation library, and register it:

```cmake
include("${sight_DIR}/compute/register.cmake")
include("${sight_DIR}/compute/KokkosKernels.cmake")

sight_add_target(compute_mesh TYPE LIBRARY)
target_link_libraries(compute_mesh PUBLIC sight::compute)
sight_compute_register_operation(example::compute::mesh::remesh TARGET compute_mesh)
sight_compute_register_kokkos_kernel(NAME remesh)
```

The consumer namespace is independent of Sight. For this example, providers are generated in
`example::compute::mesh` and adapters in `example::compute::detail::{serial,parallel}`. Use `TARGET` to record the
operation library's dependencies; `sight_compute_get_operation_targets()` exposes them to backend generation.

### Build Kokkos kernels

Use `compute/<operation-folder>/parallel/<name>.hxx` for the adapter. Imported targets provide dependencies and
compile options, not compilers. HIP and SYCL may need child projects using their vendor compilers; keep vendor flags
and headers private to the kernel target.

`KokkosBackends` supports `COMPONENTS threads`, `cuda`, `hip`, or `sycl` to import only the requested package.
Without components it imports all installed backends. `KokkosBackends_<backend>_CONFIG` reports which backend
packages are installed without importing unrequested ones.

`ConsumerKernels.cmake` provides `sight_compute_export_operation_targets()` and
`sight_compute_add_consumer_kernels()` for HIP/SYCL child builds. These use the operation targets' build-tree exports.
`Compilers.cmake` provides shared HIP and oneAPI compiler discovery; `SyclArchitecture.cmake` provides the shared SYCL
architecture resolver.

### Register consumer implementations and tests

For lifecycle plugins, pass `REGISTRATION_FUNCTION <unique_name>` to the CPU/Kokkos source generator, then call that
function from the module's `plugin.cpp` `start()` method. This also applies when the registration function belongs to
a separate vendor-compiled library. Generate sources before creating the module:

```cmake
sight_add_target(module_compute_cpu TYPE MODULE SOURCES "${registration_source}" "${plugin_source}")
```

Use `sight_compute_generate_builtin_backend_plugin()` for standard backend manifests. Its defaults preserve Sight's
built-in plugin IDs and implementations; consumer modules can override `PLUGIN_NAMESPACE`, `REQUIREMENT`,
`IMPLEMENTATIONS`, and `OUTPUT` while using the same generator:

```cmake
sight_compute_generate_builtin_backend_plugin(
    cuda
    PLUGIN_NAMESPACE example::module::compute
    REQUIREMENT sight::module::compute::cuda
    IMPLEMENTATIONS cuda:cuda
)
```

For a consumer operation manifest, pass `NO_EXTENSION_POINT` to `sight_compute_generate_operation_plugin()`; Sight
declares the shared extension point. `sight_compute_add_registered_kernel_tests()` accepts `MODULE_PREFIX`,
`OUTPUT_SOURCES`, and `RESTART_MODULE`. When using `OUTPUT_SOURCES`, append its optional
`<output>_CTEST_PROPERTIES` file to `TEST_INCLUDE_FILES` after creating the test target so unavailable GPU execution
is reported as skipped.

For a manually registered non-Kokkos implementation, use the factory macro directly:

```cpp
SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(example::module::compute::cpu::median, make_median);
```

The first argument is the implementation ID from its declaration; the second is the factory function. This lets a
vendor-compiled implementation register without exposing its concrete device type to the host compiler.
