# PCB assembly markings

Match each short printed code to the value, package and part number in the board’s table. Repeated codes group matching values and packages with the same BOM part number where one is specified. Use the project BOM for any further sourcing or assembly requirements. The references locate the footprints in KiCad.

The underside parts keys use the printed codes and reference designators. Mounting holes and bare board features are omitted. Each jumper keeps its own identifier.

- **Dot** follows the component’s pin-1 cue. For L1 it follows the polarity dot toward the +1V1 pad. That is pad 1 on Base A1 and A1 2-Slot, and pad 2 on Processing A3.
- **Plus** identifies the positive lead or terminal of a polarized capacitor.
- **LED A1 pixel bar** matches the package-mark edge along the GND/DI side. Verify the actual tape orientation on the first footprint. [Worldsemi WS2812C-2020-V6 datasheet](https://datasheet.lcsc.com/datasheet/pdf/8c7f104c99e52e4adb687ae84e594e95.pdf?productCode=C55109522#page=2)
- **Stack and connector dots** are on the mounting face of the part. Read bottom-side plots from the underside.
- Distinctive packages and mechanically keyed connectors can be identified by their footprint. Factory fabrication ZIPs already in the repository predate these markings.

## Audio A1 PJ-3200

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| A | 2.2u / 16V | 0805 | See BOM | C1, C2, C3, C4 |
| B | 1n / C0G | 0805 | See BOM | C5, C6, C7, C8 |
| C | 100n | 0805 | See BOM | C9, C10, C15, C16, C22, C23, C24, C26, C28, C30, C100, C101 |
| D | 10u / 10V | 0805 | See BOM | C17 |
| E | 2.2u / 10V | 0805 | See BOM | C18, C20 |
| F | 4.7u / 10V | 0805 | See BOM | C19 |
| G | 2.2u / 6.3V | 0805 | See BOM | C21 |
| H | 1u | 0805 | See BOM | C25, C27, C29, C31, C33 |
| J | 100n | 0603 | See BOM | C32 |
| K | 100R | 0805 | See BOM | R1, R2, R3, R4, R9, R10, R11, R12 |
| L | 1M | 0805 | See BOM | R5, R6, R7, R8, R13, R14, R15, R16 |
| M | 0R | 0603 | See BOM | R17 |
| N | 33R | 0805 | See BOM | R18 |
| P | 10k | 0805 | See BOM | R19, R20, R22, R100, R101, R102, R103, R104, R105 |
| R | 100k | 0805 | See BOM | R21, R23, R24 |
| S | TLV75533PDBVR | SOT23_5_DBV_a88c5 | TLV75533PDBVR | U2 |
| T | TLV75518PDBVR | SOT23_5_DBV_a88c5 | TLV75518PDBVR | U3 |
| U | TPS3808G33DBVR | SOT23_6_DBV_d8f03 | TPS3808G33DBVR | U4 |
| V | TPS3808G18DBVR | SOT23_6_DBV_d8f03 | TPS3808G18DBVR | U5 |
| WE | EEPROM WRITE ENABLE (DNP short) | SolderJumper2_597eb | See BOM | JP100 |

## Base A1

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| 2 | 15k 1% | 0805 | See BOM | R31 |
| 3 | 15k 1% | 0603 | See BOM | R32 |
| 4 | 20k 1% (1.3A typ; verify) | 0805 | See BOM | R92 |
| 5 | 100k | 0805 | See BOM | R94 |
| 6 | 4.7k | 0805 | See BOM | R1000, R1001, R1010, R1011 |
| 7 | TPD2EUSB30DRTR | TI_DRT_SOT_9X3_e6f8e | See BOM | U8, U9 |
| A | 4.7u X5R | 0603 | See BOM | C1, C3 |
| B | 4.7u X5R | 0805 | See BOM | C2 |
| C | 15p C0G | 0603 | See BOM | C4, C5 |
| D | 100n | 0603 | See BOM | C6, C7, C8, C9, C10, C11, C12, C13, C14, C17, C18, C19, C20 |
| E | 100n | 0805 | See BOM | C21, C27, C100 |
| F | 10u X7R | 0805 | See BOM | C22 |
| G | 1u X7R | 0805 | See BOM | C23 |
| H | 10n / 25V | 0805 | See BOM | C24 |
| J | 10u X7R | 1206 | See BOM | C25 |
| K | 4.7u / 10V | 1206 | See BOM | C31 |
| L | 10u | 0805 | See BOM | C90 |
| M | BSS138 | SOT23_BSS138_legacy | See BOM | Q1, Q2 |
| N | 33R | 0603 | See BOM | R1 |
| P | 1k | 0603 | See BOM | R2 |
| R | 10k | 0603 | See BOM | R3, R4 |
| S | 2.2k | 0603 | See BOM | R5 |
| T | 1k | 0805 | See BOM | R6 |
| U | 10k | 0805 | See BOM | R7, R8, R9, R10, R11, R13, R93, R95, R96, R200, R201, R210, R211, R220, R221, R230, R231, R1020, R1021 |
| V | 100k 0.5% | 0805 | See BOM | R14 |
| W | 27R | 0603 | See BOM | R18, R19 |
| X | 22R | 0603 | See BOM | R21, R22, R23 |
| Y | 5.1k 1% | 0805 | See BOM | R27, R28, R90, R91 |
| Z | 22R (trial) | 0603 | See BOM | R29, R30 |

## Compact Base A0

Match L1’s package dot to pad 1 on the +1V1 side.

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| 4 | 20k 1% (1.3A typ; verify) | 0805 | See BOM | R92 |
| 5 | 100k | 0805 | See BOM | R94 |
| 6 | 4.7k | 0805 | See BOM | R210, R211, R1000, R1001, R1010, R1011 |
| 8 | 1M | 0805 | See BOM | R301, R302, R303, R304 |
| A | 4.7u X5R | 0603 | See BOM | C1, C3 |
| B | 4.7u X5R | 0805 | See BOM | C2 |
| C | 15p C0G | 0603 | See BOM | C4, C5 |
| D | 100n | 0603 | See BOM | C6, C7, C8, C9, C10, C11, C12, C13, C14, C17, C18, C19, C20 |
| E | 100n | 0805 | See BOM | C21, C27 |
| F | 10u X7R | 0805 | See BOM | C22 |
| G | 1u X7R | 0805 | See BOM | C23 |
| H | 10n / 25V | 0805 | See BOM | C24, C301, C302 |
| L | 10u | 0805 | See BOM | C90 |
| M | BSS138 | SOT23_BSS138_legacy | See BOM | Q1, Q2 |
| N | 33R | 0603 | See BOM | R1 |
| P | 1k | 0603 | See BOM | R2 |
| R | 10k | 0603 | See BOM | R3, R4 |
| S | 2.2k | 0603 | See BOM | R5 |
| T | 1k | 0805 | See BOM | R6 |
| U | 10k | 0805 | See BOM | R7, R8, R9, R10, R11, R93, R95, R96, R300, R1020, R1021 |
| W | 27R | 0603 | See BOM | R18, R19 |
| X | 22R | 0603 | See BOM | R21, R22, R23 |
| Y | 5.1k 1% | 0805 | See BOM | R27, R28 |

## Base A1 2-Slot

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| 2 | 15k 1% | 0805 | See BOM | R31 |
| 3 | 15k 1% | 0603 | See BOM | R32 |
| 4 | 20k 1% (1.3A typ; verify) | 0805 | See BOM | R92 |
| 5 | 100k | 0805 | See BOM | R94 |
| 6 | 4.7k | 0805 | See BOM | R1000, R1001, R1010, R1011 |
| 7 | TPD2EUSB30DRTR | TI_DRT_SOT_9X3_e6f8e | See BOM | U8, U9 |
| A | 4.7u X5R | 0603 | See BOM | C1, C3 |
| B | 4.7u X5R | 0805 | See BOM | C2 |
| C | 15p C0G | 0603 | See BOM | C4, C5 |
| D | 100n | 0603 | See BOM | C6, C7, C8, C9, C10, C11, C12, C13, C14, C17, C18, C19, C20 |
| E | 100n | 0805 | See BOM | C21, C27, C100 |
| F | 10u X7R | 0805 | See BOM | C22 |
| G | 1u X7R | 0805 | See BOM | C23 |
| H | 10n / 25V | 0805 | See BOM | C24 |
| J | 10u X7R | 1206 | See BOM | C25 |
| K | 4.7u / 10V | 1206 | See BOM | C31 |
| L | 10u | 0805 | See BOM | C90 |
| M | BSS138 | SOT23_BSS138_legacy | See BOM | Q1, Q2 |
| N | 33R | 0603 | See BOM | R1 |
| P | 1k | 0603 | See BOM | R2 |
| R | 10k | 0603 | See BOM | R3, R4 |
| S | 2.2k | 0603 | See BOM | R5 |
| T | 1k | 0805 | See BOM | R6 |
| U | 10k | 0805 | See BOM | R7, R8, R9, R10, R11, R13, R93, R95, R96, R200, R201, R210, R211, R1020, R1021 |
| V | 100k 0.5% | 0805 | See BOM | R14 |
| W | 27R | 0603 | See BOM | R18, R19 |
| X | 22R | 0603 | See BOM | R21, R22, R23 |
| Y | 5.1k 1% | 0805 | See BOM | R27, R28, R90, R91 |
| Z | 22R (trial) | 0603 | See BOM | R29, R30 |

## LED A1

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| A | 100n | 0805 | GRM21BR71E104KA01L | C1, C2, C3, C4, C5, C6, C7, C8, C9, C10, C11, C12, C13, C14, C15, C16, C17, C18, C19, C20, C21, C22, C23, C24, C25, C26, C27, C28, C29, C30, C31, C32, C33, C34, C35, C36, C37, C38, C39, C40, C41, C42, C43, C44, C45, C46, C47, C48, C49, C50, C51, C52, C53, C54, C55, C56, C57, C58, C59, C60, C61, C62, C63, C64, C100, C101, C121 |
| B | 10u | 0805 | CL21A106KAYNNNE | C103, C120 |
| C | 2.2u X7R | 0805 | GRM21BR71C225KA12L | C104, C105 |
| D | 10k | 0805 | RC0805FR-0710KL | R100, R101, R102, R105, R106, R107 |
| E | 100R | 0805 | RC0805FR-07100RL | R120, R122 |
| F | 100k | 0805 | RC0805FR-07100KL | R121 |
| G | TLV75533PDBVR | TI_DBV0005A_SOT23_5 | TLV75533PDBVR | U103 |
| H | SN74AHCT1G125DBVR | TI_DBV0005A_SOT23_5 | SN74AHCT1G125DBVR | U110 |
| C122 | 100uF 10V | 5 mm radial, 2 mm pitch | EEUFR1A101 | C122 |
| D1–D64 | RGB pixel | 2020 | WS2812C-2020-V6 | D1–D64 |
| U100 | TCA9546A I2C switch | TSSOP-16 | TCA9546APWR | U100 |
| U101 | AT24C02C EEPROM | SOIC-8 | AT24C02C-SSHM-T | U101 |
| J100, J101 | Lower stack headers | 1×14 through-hole | M20-9991445 | J100, J101 |
| J110, J111 | RGB and 5 V expansion headers | 1×4 through-hole | M20-9990445 | J110, J111 |
| JP110 | LED power selector | 1×3 through-hole | M20-9990345 | JP110 |
| JP111 | RGB source selector | 1×3 through-hole | M20-9990345 | JP111 |
| WE | EEPROM WRITE ENABLE (DNP short) | SolderJumper2_597eb | See BOM | JP100 |

The array is marked at its first and last pixels, **D1** and **D64**. Fit one M7567-05 shunt on each selector.

## Processing A3

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| 2 | TS3USB30EDGSR | VSSOP_10_3x3mm_P0_5mm | LCSC C41368096 | U7, U10 |
| 3 | TPD2EUSB30DRTR | TI_DRT_SOT_9X3 | LCSC C97502 | U8, U9 |
| A | 4.7u X5R | 0805 | LCSC C1779 | C1, C2, C3 |
| B | 15p C0G | 0603 | LCSC C1644 | C4, C5 |
| C | 100n | 0603 | LCSC C14663 | C6, C7, C8, C9, C10, C11, C12, C13, C14, C17, C18, C19 |
| D | 100n | 0805 | LCSC C28233 | C20, C21, C27, C29, C30, C100, C101 |
| E | 10u X7R | 0805 | LCSC C117956 | C22 |
| F | 1u X7R | 0805 | LCSC C28323 | C23 |
| G | 10n / 25V | 0805 | LCSC C1710 | C24 |
| H | 4.7u X7R 10V | 0805 | LCSC C87998 | C31 |
| J | 1u | 0805 | LCSC C28323 | C102 |
| K | 10u | 0805 | LCSC C117956 | C103 |
| L | BSS138 | SOT_23 | LCSC C5224260 | Q1, Q2 |
| L | BSS138 | SOT_23_66703 | LCSC C5224260 | Q100 |
| M | 33R | 0603 | LCSC C23140 | R1 |
| N | 1k | 0603 | LCSC C21190 | R2 |
| P | 10k | 0805 | LCSC C17414 | R3, R4, R7, R8, R9, R10, R11, R15, R17, R20, R34, R100, R101, R102, R103, R104, R105, R106, R107 |
| R | 2.2k | 0805 | LCSC C17520 | R5 |
| S | 1k | 0805 | LCSC C17513 | R6 |
| T | 100k 0.5% | 0805 | LCSC C5184177 | R14 |
| U | 100k | 0805 | LCSC C149504 | R16, R25, R26, R126 |
| V | 22R (trial) | 0603 | LCSC C23345 | R19, R18, R29, R30 |
| W | 5.1k 1% | 0805 | LCSC C27834 | R27, R28 |
| WE | EEPROM WRITE ENABLE (DNP short) | SolderJumper2_597eb | See BOM | JP100 |
| X | 15k 1% | 0805 | LCSC C17475 | R31, R32 |
| J104, J105 | EXPANSION 1x06 (DNP) | Expansion_1x06_2_54 | See BOM | J104, J105 |
| Y | 24.9k 1% (REVIEW) | 0805 | LCSC C155691 | R108 |
| Z | 33R | 0805 | LCSC C17634 | R120, R121, R122, R123, R124, R125 |

Use the KiCad fabrication layers or the assembly lookup for these crowded placements, listed in KiCad board coordinates.

- R19 (V) at (36.73, 18.85) mm on the top
- R31 (X) at (49.00, 15.50) mm on the top
- J104 at (2.00, 25.00) mm on the top

## Spacer A2

The pin-1 labels identify the connectors on each face.

## UI A1 TWTADE

| Mark | Part | Package | BOM part number | References |
| --- | --- | --- | --- | --- |
| A | 4.7u X7R | 0805 | See BOM | C69 |
| B | 100n | 0805 | See BOM | C100, C101, C110 |
| C | 10u | 0805 | See BOM | C103 |
| D | 2.2u X7R | 0805 | See BOM | C104, C105 |
| E | 10k | 0805 | See BOM | R4, R5, R100, R101, R102, R105 |
| F | 4.7k | 0805 | See BOM | R120, R121, R122, R123, R124, R125, R126, R127, R128, R129, R130, R131 |
| WE | EEPROM WRITE ENABLE (DNP short) | SolderJumper2_597eb | See BOM | JP100 |

