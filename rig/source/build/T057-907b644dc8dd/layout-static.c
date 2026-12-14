#include "assembly.h"
#define CHECK(x) _Static_assert((x), #x)
CHECK(_Alignof(mm2_device)==8);
CHECK(_Alignof(struct mm2_restore_record)==8);
CHECK(_Alignof(struct mm2_bus_sample)==4);
CHECK(_Alignof(mm2_local)==8);
CHECK(sizeof(mm2_assembly)==0xcf0);
CHECK(sizeof(mm2_device)==0x880);
CHECK(sizeof(mm2_local)==0x348);
CHECK(sizeof(struct mm2_restore_record)==0xe8);
CHECK(sizeof(struct mm2_bus_sample)==0x18);
CHECK(offsetof(mm2_assembly, device)==0xd8);
CHECK(offsetof(mm2_assembly, local)==0x958);
CHECK(offsetof(mm2_device, restore)==0x798);
CHECK(offsetof(struct mm2_restore_record, before)==0x40);
CHECK(offsetof(struct mm2_restore_record, after)==0x58);
CHECK(offsetof(struct mm2_restore_record, magic)==0x70);
CHECK(offsetof(struct mm2_restore_record, controller_rows)==0xe0);
