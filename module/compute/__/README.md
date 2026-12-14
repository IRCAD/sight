# Runtime backend selection

Applications can use `sight::module::compute::selector` to activate a persisted backend when the application
starts. The service probes available devices to fill `data.range`. If the saved backend is missing or unavailable, it
notifies the user, activates the CPU backend, and updates the saved preference to `cpu`.

Declare `sight::module::compute` as an application dependency, then bind the selected backend and the available choices:

```xml
<object uid="compute_backend" type="sight::data::string" preference="true" value="cpu" />
<object uid="compute_backend_range" type="sight::data::string" />

<service uid="compute_backend_selector" type="sight::module::compute::selector">
    <data selection="${compute_backend}" range="${compute_backend_range}" />
</service>

<service uid="compute_backend_notifier" type="sight::module::ui::qt::notifier" />
<connect>
    <signal>compute_backend_selector/notification_created</signal>
    <slot>compute_backend_notifier/add_notification</slot>
</connect>
```

Expose the preference through `sight::module::ui::qt::settings` to let users choose a backend for the next launch:

```xml
<item data="${compute_backend}" values="${compute_backend_range}" name="Compute backend" widget="combobox" />
```

The selector owns compute dispatch while it is running. Stopping it restores automatic dispatch. GPU runtime ownership
is process-wide, so changing the persisted choice takes effect after restarting the application. Threads is a
programmatic execution backend, not a separate selector choice.
