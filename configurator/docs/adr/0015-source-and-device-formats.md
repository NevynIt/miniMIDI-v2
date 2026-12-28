# Editable sources and prepared device data

Use documented YAML as the editable source for component profiles, hardware designs, firmware configurations, racks and songs. Compatibility belongs to the format, independently of the editor.

The configurator prepares optimized binary representations of the data needed on the target. The device can load these directly without parsing YAML or repeating the preparation work on each load. This does not require installing the component catalogue on the device.

For each file type, YAML and its binary representation must have equal expressive power. The configurator must recover an editable equivalent from the binary alone, including changes saved on the device. Optimizations must preserve the information needed to reconstruct the design.

Test both conversion directions by comparing the data and its meaning. Include a rack or song edited on the device and reopened without its original YAML source.

## Random access and precomputed values

The binary formats must support direct access to a requested item without scanning preceding records or loading the whole file into RAM. The configurator may store redundant derived values and indexes when they reduce work or memory on the device. These values must agree with the editable data, including after device-side edits.

Test a lookup near the end of a large file. Record bytes read and peak working memory. After editing a source value, check that the next lookup cannot silently return an outdated derived result.

## Format evolution

Version each of the five formats independently. The configurator handles conversion of older files when needed and prepares a binary version supported by the target. Firmware need not interpret every historical format. A file format version is separate from the revision of a component profile in the catalogue.
