# Keep global buffer numbers fixed across packages in the rack prototype

This records the original rack format. [Installation-time linking](0019-link-named-buffers-at-installation.md) replaces the numeric connection rule in the target design.

The same shared address is an intentional connection, even across independently compiled packages. If both Piano and Reverb use B3[0], the loader must leave both operands pointing at the same cell. Automatic renumbering would silently break that connection. Explicitly private scratch storage stays local.

Use the same instruction interface for persistent and streaming buffers. Persistent cells retain their values, while streaming windows follow the audio timeline. Browser audio and eventual device transports bind to these windows as described in the [buffer research](../original-buffers.md). The transport owns its physical slot assignments.
