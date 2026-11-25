# Runtime backend selection

Applications use automatic backend selection unless they configure the optional
`sight::module::compute::selector::selector` service. Add `module_compute_selector` to the application's dependencies
and a UI implementation such as `sight::module::ui::qt` for the selection dialog.

Declare a preference-marked selection string and a range string, then wire the selector to a choice dialog and a
notification consumer. Connect compute-dependent workflows to `ready`; the selector remains pending and requests
another choice after an unavailable backend instead of silently falling back:

```xml
<object uid="compute_backend" type="sight::data::string" preference="true" />
<object uid="compute_backend_range" type="sight::data::string" />

<service uid="compute_backend_selector" type="sight::module::compute::selector::selector">
    <data selection="${compute_backend}" range="${compute_backend_range}" />
</service>

<service uid="compute_backend_dialog" type="sight::module::compute::selector::choice_dialog">
    <data range="${compute_backend_range}" />
</service>

<service uid="compute_backend_notifier" type="sight::module::ui::qt::notifier" />

<connect>
    <signal>compute_backend_selector/selection_requested</signal>
    <slot>compute_backend_dialog/show</slot>
</connect>
<connect>
    <signal>compute_backend_dialog/selected</signal>
    <slot>compute_backend_selector/try_selection</slot>
</connect>
<connect>
    <signal>compute_backend_dialog/canceled</signal>
    <slot>compute_backend_selector/request_selection</slot>
</connect>
<connect>
    <signal>compute_backend_selector/notification_created</signal>
    <slot>compute_backend_notifier/add_notification</slot>
</connect>
```

Connect `compute_backend_selector/ready` to the application-specific slot that starts compute-dependent services or
enables compute actions. Without the selector, dispatch uses automatic backend selection.

Add this item to an existing `sight::module::ui::qt::settings` service to let users change the choice for the next
launch:

```xml
<item data="${compute_backend}" values="${compute_backend_range}" name="Compute backend" widget="combobox" />
```

On first launch, the dialog requests a choice; later launches try the saved selection. The selector commits the
selection and emits `ready` only after successful activation. If the selected GPU backend is unavailable, it warns
and requests another choice. Compute operations do not dispatch while selection is unresolved. Stopping the selector
restores automatic dispatch.

The choice list comes from enabled backend module descriptors and does not guarantee that a GPU is present. Before
loading a GPU backend, the selector uses the [device probes](../probe/README.md). Threads is a programmatic execution
backend, not a separate selector choice.

Kokkos runtime ownership is process-wide. After initialization is attempted, the process cannot switch to another
Kokkos backend; restart the application to choose a different runtime. CPU reference operations remain available.
See the [compute overview](../README.md) for automatic dispatch behavior.
