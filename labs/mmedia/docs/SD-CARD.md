# Storage guide

Use this reference layout on the card, or mirror it on a computer. No drive letter is required. The browser reads the selected folder without changing it. A mounted miniMIDI USB snapshot can only show files included by the device. Keep presets and their referenced samples together.

    miniMIDI/
      Samples/
        SF2/
          GM/
          Pianos/
          Electric Keys/
          Organs/
          Synths/
          Bass/
          Drums/
          Orchestra/
        DecentSampler/
          Banjo Ukulele.dsbundle/
            Banjo Ukulele.dspreset
            Samples/
              ...
        library.json                 optional
      MIDI/                          optional convention
        Demos/
        Songs/

Keep each .sf2 or .sf3 intact. Extra category folders such as Guitars, World and Experimental work. The immediate parent supplies the category. A .dsbundle here is an extracted directory. Remove redundant outer wrappers only. Preserve the preset's relative paths, including sample and artwork subfolders. The scanner also handles individual .dspreset files. Extract archives outside the lab and outside the public web root. Retain the publisher's license and attribution notes.

Choose miniMIDI to include sibling MIDI songs. Choosing Samples alone limits discovery to that subtree. MIDI files can also be added in Compare. An old Guide directory, Windows launchers, SpessaSynth installation and Node executable are unnecessary for this lab.

## Custom titles and credits

Copy [library.example.json](library.example.json) to Samples/library.json and edit the entries. Version 1 accepts an instruments array with path, name and credit strings. Use exact relative paths with forward slashes, including the bundle directory suffix. For a standalone preset use its filename. Matching entries replace catalog identity and artwork to avoid false attribution. An invalid manifest is ignored. Do not rely on filename matches for licensing.

## Scope

This describes browser discovery and the reference SD collection. It does not claim that miniMIDI firmware can load these formats, address these file sizes or use this folder layout directly. The optional MIDI folders and JSON file are proposed lab conventions.
