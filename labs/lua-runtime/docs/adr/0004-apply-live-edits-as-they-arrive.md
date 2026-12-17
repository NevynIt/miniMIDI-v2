# Apply live edits as they arrive

Experimenters want to hear each edit and can deliberately let controllers compete. Apply individual live changes in order, keep the last applied value and leave completed changes in place if a later command fails. This avoids keeping an undo log, conflict tracker or subscriber list on the Pico.

The [startup script](0003-boot-without-lua.md) is the exception for configuration changes. The device needs a playable fallback before the operator has a console.
