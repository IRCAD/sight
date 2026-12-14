# Compute

Sight's compute libraries provide backend-independent operations with CPU, Threads, CUDA, HIP and SYCL
implementations. Link the operation library you need, such as `compute_image`; backend modules provide the kernels.
Core and data libraries have no Kokkos dependency.

## Calling an operation

Activate the required backend runtime and include its module in the application's dependencies. Then call the
operation API with locked Sight objects. The API accepts object references, not lock wrappers or raw host pointers.

Backend selection follows these rules:

| Selection | Behavior |
|---|---|
| Automatic | First active implementation in CUDA, SYCL, HIP, Threads, CPU order. |
| CPU | Uses Threads when active and supported; otherwise CPU. |
| Explicit GPU backend | Requires that backend and operation; no fallback. |

Dispatch throws `std::logic_error` if the runtime or implementation is unavailable. Supported pixel types may vary
by backend.

### Buffer access

Object locks protect object state. Dump locks keep host allocations available. Buffer-access guards coordinate
reads and writes to shared storage:

| Access | Effect |
|---|---|
| `read_access()` | Allows concurrent readers. |
| `write_access()` | Excludes other buffer scopes and allocation changes. |
| `guard.data()` | Returns current host bytes, downloading if necessary. |
| `guard.writable_data()` | Returns current host bytes and invalidates the device copy. Requires write access. |

Acquiring a guard alone does not transfer data. Keep it alive while using its pointers. Guards stay on their acquiring
thread; nested scopes on the same storage throw.

Existing pointers and iterators also materialize current contents. Mutable access invalidates the device copy.
Keep a dump lock while using these pointers; do not retain them across compute writes or use them concurrently
with compute. Mutable host access inside a read-only buffer scope throws.

### GPU residency and memory budget

Completed device allocations belong to shared buffer storage, so shallow aliases and successive service updates
reuse them. Operations compute into private staging and publish only completed results. CPU reads download lazily;
metadata access does not. Incompatible backend or pixel-type representations transfer through host memory.

The resource manager has a default budget of **1 GiB per execution domain**, including staging allocations.
An execution domain currently uses the backend's selected default device; explicit multi-device selection is not
supported.

- Set the budget with `resource_manager::get().set_budget(bytes)` before allocation or after `drain()`.
- Eviction uses least-recently-used order based on successful use. Active scopes and leased representations are skipped.
- Device-only contents are downloaded before eviction.
- Allocation fails if the request exceeds the budget or insufficient inactive capacity can be reclaimed.
- `statistics()` reports resident bytes, allocations, evictions and transfers.

### Errors and shutdown

Host access and content comparisons may throw during download, including comparisons of objects containing images
or arrays. Downloads write directly to host storage. On failure, host bytes remain stale and protected against
dumping, the device copy is retained, and the error propagates. Subsequent host access retries the download.

Service updates log standard exceptions and propagate them through their futures. Observe asynchronous futures when
handling failures. Use slots or `worker::post_task()` to capture asynchronous exceptions; raw worker callbacks and
GUI event handlers must catch and report them.

Shutdown rejects new operations, waits for admitted calls, drains cached resources, then finalizes Kokkos.
Release buffer scopes before stopping a backend. Call `drain()` explicitly to handle writeback failures before
shutdown: failure to preserve data during the module's stop is fatal.

## Implementing an operation

### API and execution

Define an exported, backend-neutral `operation_provider` subclass and a public wrapper. Put common validation in
the wrapper; declare backend-specific type support in `supports_type()`.

Use `extension::dispatch<Provider>()` around allocation, computation and publication:

```cpp
extension::dispatch<flip_provider>(backend, [&](flip_provider& provider)
{
    detail::validate_image(input);
    detail::execute(input, output, provider, &flip_provider::flip, axes);
});
```

For images, `detail::execute()` creates a private result for the provider, validates it, then publishes its contents
and pixel descriptor. The provider allocates the result and chooses its dimensions, type, format and empty-input
behavior, including when sizing requires backend computation. Threshold and flip preserve the input layout and
skip kernels for empty inputs.

The input reference lets the helper reject layout changes when input and output share storage. Detach the output
before changing such a layout. Input and result descriptors must match their storage. Other metadata and signals
remain the caller's responsibility.

Provider rules:

- Borrow arguments only for the call; do not retain pointers, locks or provider references afterward.
- Release input buffer scopes before publishing, including for in-place operations.
- Use `host_device_buffer` with shared storage and a matching access guard for Kokkos buffers.
  Input buffers reuse cached data; output buffers allocate staging; in/out buffers initialize staging from current data.
- Fence kernel work before publishing or releasing borrowed memory.
- Use Sight's runtime; do not initialize or finalize Kokkos or acquire a second runtime lease.

Dispatch runs Kokkos callbacks synchronously on the thread that initialized the runtime and keeps it alive until
the callback and its cleanup finish. CPU reference callbacks run on the calling thread. Acquire buffer access
inside the callback and fence GPU work there before publishing results or returning.
Raw provider lookup in `extension::kernel` is for discovery and tests.

### Registration

1. Add the operation library under `lib/compute/` and include it from the parent CMake file.
2. Register the operation using its qualified name:

   ```cmake
   sight_compute_register_operation(sight::compute::mesh::median)
   ```

3. Implement a CPU reference provider and register its factory:

   ```cpp
   SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(example::module::compute::cpu::median, make_median);
   ```

4. Declare the implementation in the backend module's `rc/plugin.xml`:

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

The class is the implementation ID; the type is the provider's `classname()`. Backend IDs are `cpu`, `threads`,
`cuda`, `hip` and `sycl`. Duplicate operation/backend declarations require distinct runtime qualifiers.
Modules need a plugin registered with `SIGHT_REGISTER_PLUGIN`, including `library="true"` modules.

Declarations are parsed on first dispatch. Dispatch starts the implementation module on demand, but this does not
replace backend runtime activation. After adding or enabling modules, refresh declarations with
`extension::kernel::parse_plugin_infos()`. Conflicting declarations are rejected without replacing the registry.

### Kokkos implementations

Place the adapter at `compute/<folder>/parallel/<name>.hxx` and register it with
`sight_compute_register_kokkos_kernel(NAME ...)`. CMake generates backend declarations, registrations and test wrappers;
do not add per-operation entries to backend manifests. Generated files belong in the build tree.

Keep Kokkos out of the public API and CPU reference. Define compile-time dispatch types in the adapter and match
them in `supports_type()`. Register `FLOAT64` only if supported; use `SYCL_ADAPTER_ARGUMENTS` for SYCL-specific support.
Put the shared kernel tests in `compute/<folder>/test/kernels/<name>.hpp`.

To expose an operation in application XML, add a `service::filter` that calls it from `updating()` and register the
service through `service::extension::factory`.

## External projects

External projects can add operations for existing backend IDs using Sight's installed helpers and Kokkos packages.
Do not build another Kokkos runtime.

```cmake
include("${sight_DIR}/compute/register.cmake")
include("${sight_DIR}/compute/KokkosKernels.cmake")

sight_add_target(compute_mesh TYPE LIBRARY)
target_link_libraries(compute_mesh PUBLIC sight::compute)
sight_compute_register_operation(example::compute::mesh::remesh TARGET compute_mesh)
sight_compute_register_kokkos_kernel(NAME remesh)
```

The operation namespace is project-specific. Here providers use `example::compute::mesh`, and adapters use
`example::compute::detail::{serial,parallel}`. `TARGET` records dependencies for backend generation.

### Building backends

Imported Kokkos targets supply dependencies and flags, not compilers. HIP and SYCL may require vendor-compiled child
projects. Keep vendor headers and options private to kernel targets.

| Helper | Purpose |
|---|---|
| `KokkosBackends` | Imports installed backends; `COMPONENTS threads cuda hip sycl` limits imports to the selected components. |
| `KokkosBackends_<backend>_CONFIG` | Reports an installed package without importing it. |
| `sight_compute_get_operation_targets()` | Returns registered operation-library targets. |
| `ConsumerKernels.cmake` | Provides `sight_compute_export_operation_targets()` and `sight_compute_add_consumer_kernels()` for HIP/SYCL child builds. |
| `Compilers.cmake` | Discovers HIP and oneAPI compilers. |
| `SyclArchitecture.cmake` | Resolves SYCL architecture settings. |

### Plugins and tests

Pass `REGISTRATION_FUNCTION <unique_name>` to the CPU/Kokkos source generator and call the generated function from
the module plugin's `start()`. Generate sources before creating the module, including when registration lives in a
vendor-compiled library:

```cmake
sight_add_target(module_compute_cpu TYPE MODULE SOURCES "${registration_source}" "${plugin_source}")
```

Use `sight_compute_generate_builtin_backend_plugin()` for backend manifests. Override its defaults for consumer modules:

```cmake
sight_compute_generate_builtin_backend_plugin(
    cuda
    PLUGIN_NAMESPACE example::module::compute
    REQUIREMENT sight::module::compute::cuda
    IMPLEMENTATIONS cuda:cuda
)
```

The built-in CPU manifest declares the shared operation extension point with
`sight_compute_generate_builtin_backend_plugin(cpu OPERATION_EXTENSION_POINT)`, alongside its CPU implementations.
This keeps the extension point with the backend that declares those operations. Consumer modules can still generate
their operation inventory with `sight_compute_generate_operation_plugin()` and pass `NO_EXTENSION_POINT` because Sight
already owns the shared extension point.

For tests, `sight_compute_add_registered_kernel_tests()` accepts `MODULE_PREFIX`, `OUTPUT_SOURCES` and `RESTART_MODULE`.
With `OUTPUT_SOURCES`, append the optional `<output>_CTEST_PROPERTIES` file to the test target's `TEST_INCLUDE_FILES`
so unavailable GPUs are reported as skipped.

## Tests

| Target | Coverage |
|---|---|
| `compute_image_ut` | Image validation, dispatch and staged-result publication. |
| Backend kernel tests | Operation results and device residency on each enabled backend. |
| `compute_resource_manager_ut` | Production threshold/flip/threshold service pipeline: transfers, results, metadata, signals and memory accounting. Selects CUDA, HIP or SYCL; skips when none is usable. |
