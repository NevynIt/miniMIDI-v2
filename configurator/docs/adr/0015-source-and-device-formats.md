# Editable sources and prepared device data

Use documented YAML as the editable source for component profiles, hardware designs, firmware configurations, racks and songs. Compatibility belongs to the format, independently of the editor.

The configurator prepares optimized binary representations of the data needed on the target. The device can load these directly without parsing YAML or repeating the preparation work on each load. This does not require installing the component catalogue on the device.

For each file type, YAML and its binary representation must have equal expressive power. The configurator must recover an editable equivalent from the binary alone, including changes saved on the device. Optimizations must preserve the information needed to reconstruct the design.

Test both conversion directions by comparing the data and its meaning. Include a rack or song edited on the device and reopened without its original YAML source.
