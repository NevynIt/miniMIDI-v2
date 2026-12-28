# Keep USB data paths and services separate

A physical port belongs to one processor. Its role, connector, VBUS and possible data paths belong in the hardware profile. A jumper that controls multiple switches selects a complete circuit. Independent controller choices for each socket would let the user draw impossible configurations.

Hardware Designer records fixed paths, a declared selector position or a requirement to detect the position at startup. The preview changes only the drawing. The firmware planner must check every required state, including its control and recovery path. Firmware reads the selector before starting the USB controllers. Discovering attached USB devices comes afterwards.

The [USB hardware guide and firmware requirements](../../web/model/usb.md) define the saved fields, responsibility for Device interfaces and Host drivers, resource checks and replay cases. See also [commissioning](0014-usb-commissioning.md), [factory discovery](0010-factory-discovery.md), [allocation](0017-resource-allocation.md) and [USB descriptor experiments](../../../labs/usb-descriptors/README.md).
