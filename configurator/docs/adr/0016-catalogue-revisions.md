# Use the latest available component profile

A hardware design records the version of each component profile used when saved. On reopening, resolve the same component to the latest available catalogue revision, even if a correction could break compatibility. When the versions differ, show both in a warning and check the existing design against the current profile. Report conflicts without silently changing wiring.

The recorded version is informational. The configurator does not need to archive or recover older profiles. Users who need an earlier revision can supply it themselves.

## One editable library

The user's active library is a collection of YAML files. miniMIDI distributes a standard collection as a downloadable ZIP. Once imported, those files are ordinary editable profiles. Their origin gives them no special identity, priority or update behavior. “Latest available” refers to the active library. Reopening a design does not fetch a standard copy or replace local edits.
