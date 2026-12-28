# Use the latest available component profile

A hardware design records the version of each component profile used when saved. On reopening, resolve the same component to the latest available catalogue revision, even if a correction could break compatibility. When the versions differ, show both in a warning and check the existing design against the current profile. Report conflicts without silently changing wiring.

The recorded version is informational. The configurator does not need to archive or recover older profiles. Users who need an earlier revision can supply it themselves.
