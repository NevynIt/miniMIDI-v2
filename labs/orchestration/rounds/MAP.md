# Choose a branch

Generated from [the briefs](PLAN.md) by `rounds.py map`. Arrows are **required** handoffs.
The table shows direct links in both directions. Helpful results can be used in either order.
See [how to get live choices](README.md#choosing-a-branch) before starting a round.

```mermaid
flowchart LR
    R01["R01 · probe-hub"]
    R02["R02 · audio-buffers"]
    R03["R03 · sequencer"]
    R04["R04 · sequencer"]
    R05["R05 · dsp-vm"]
    R06["R06 · patchbay"]
    R07["R07 · lua-runtime"]
    R08["R08 · usb-descriptors"]
    R09["R09 · apc-emulator"]
    R10["R10 · virtual-rig"]
    R11["R11 · virtual-rig"]
    R12["R12 · dsp-vm"]
    R13["R13 · object-store"]
    R14["R14 · dsp-vm"]
    R15["R15 · audio-buffers"]
    R16["R16 · dsp-vm"]
    R17["R17 · dsp-vm"]
    R18["R18 · dsp-vm"]
    R19["R19 · usb-descriptors"]
    R20["R20 · probe-hub"]
    R21["R21 · virtual-rig"]
    R22["R22 · dsp-vm"]
    R23["R23 · stack-boot"]
    R24["R24 · sequencer"]
    R25["R25 · sequencer"]
    R26["R26 · probe-hub"]
    R27["R27 · dsp-vm"]
    R28["R28 · stack-boot"]
    R29["R29 · usb-descriptors"]
    R30["R30 · probe-hub"]
    R31["R31 · apc-emulator"]
    R33["R33 · dsp-vm"]
    R34["R34 · object-store"]
    R35["R35 · dsp-vm"]
    R36["R36 · dsp-vm"]
    R37["R37 · audio-buffers"]
    R38["R38 · probe-hub"]
    R67["R67 · audio-buffers"]
    R71["R71 · audio-buffers"]
    R72["R72 · audio-buffers"]
    R39["R39 · audio-buffers"]
    R81["R81 · audio-buffers"]
    R40["R40 · stack-boot"]
    R41["R41 · stack-boot"]
    R42["R42 · audio-buffers"]
    R69["R69 · lua-runtime"]
    R43["R43 · lua-runtime"]
    R73["R73 · stack-boot"]
    R44["R44 · stack-boot"]
    R45["R45 · usb-descriptors"]
    R46["R46 · mmedia"]
    R47["R47 · sequencer"]
    R48["R48 · virtual-rig"]
    R82["R82 · dsp-vm"]
    R83["R83 · sequencer"]
    R84["R84 · usb-descriptors"]
    R85["R85 · apc-emulator"]
    R86["R86 · lua-runtime"]
    R87["R87 · patchbay"]
    R88["R88 · usb-descriptors"]
    R89["R89 · virtual-rig"]
    R90["R90 · mmedia"]
    R91["R91 · object-store"]
    R92["R92 · sequencer"]
    R93["R93 · lua-runtime"]
    R94["R94 · apc-emulator"]
    R74["R74 · probe-hub"]
    R95["R95 · probe-hub"]
    R96["R96 · usb-descriptors"]
    R97["R97 · audio-buffers"]
    R98["R98 · mmedia"]
    R99["R99 · dsp-vm"]
    R100["R100 · patchbay"]
    R101["R101 · apc-emulator"]
    R102["R102 · usb-descriptors"]
    R103["R103 · object-store"]
    R104["R104 · stack-boot"]
    R105["R105 · apc-emulator"]
    R106["R106 · sequencer"]
    R107["R107 · lua-runtime"]
    R108["R108 · virtual-rig"]
    R109["R109 · audio-buffers"]
    R110["R110 · apc-emulator"]
    R111["R111 · probe-hub"]
    R112["R112 · usb-descriptors"]
    R113["R113 · probe-hub"]
    R114["R114 · object-store"]
    R115["R115 · mmedia"]
    R116["R116 · virtual-rig"]
    R117["R117 · patchbay"]
    R118["R118 · lua-runtime"]
    R119["R119 · dsp-vm"]
    R120["R120 · audio-buffers"]
    R121["R121 · object-store"]
    R122["R122 · usb-descriptors"]
    R123["R123 · stack-boot"]
    R124["R124 · virtual-rig"]
    R125["R125 · sequencer"]
    R126["R126 · stack-boot"]
    R127["R127 · usb-descriptors"]
    R128["R128 · dsp-vm"]
    R129["R129 · lua-runtime"]
    R130["R130 · patchbay"]
    R131["R131 · probe-hub"]
    R132["R132 · dsp-vm"]
    R133["R133 · dsp-vm"]
    R134["R134 · mmedia"]
    R135["R135 · apc-emulator"]
    R136["R136 · apc-emulator"]
    R137["R137 · stack-boot"]
    R138["R138 · object-store"]
    R139["R139 · mmedia"]
    R140["R140 · object-store"]
    R141["R141 · sequencer"]
    R142["R142 · mmedia"]
    R143["R143 · usb-descriptors"]
    R144["R144 · stack-boot"]
    R145["R145 · virtual-rig"]
    R146["R146 · mmedia"]
    R49["R49 · probe-hub"]
    R50["R50 · usb-descriptors"]
    R51["R51 · usb-descriptors"]
    R52["R52 · probe-hub"]
    R53["R53 · stack-boot"]
    R54["R54 · object-store"]
    R76["R76 · dsp-vm"]
    R55["R55 · dsp-vm"]
    R56["R56 · lua-runtime"]
    R79["R79 · usb-descriptors"]
    R57["R57 · usb-descriptors"]
    R58["R58 · usb-descriptors"]
    R59["R59 · usb-descriptors"]
    R75["R75 · patchbay"]
    R77["R77 · patchbay"]
    R60["R60 · patchbay"]
    R68["R68 · apc-emulator"]
    R78["R78 · apc-emulator"]
    R61["R61 · apc-emulator"]
    R70["R70 · dsp-vm"]
    R62["R62 · dsp-vm"]
    R63["R63 · usb-descriptors"]
    R64["R64 · dsp-vm"]
    R65["R65 · object-store"]
    R66["R66 · apc-emulator"]
    R80["R80 · usb-descriptors"]
    R147["R147 · apc-emulator"]
    R148["R148 · dsp-vm"]
    R149["R149 · mmedia"]
    R150["R150 · apc-emulator"]
    R151["R151 · patchbay"]
    R152["R152 · apc-emulator"]
    R153["R153 · p85-wrap"]
    R154["R154 · android"]
    R155["R155 · p85-wrap"]
    R156["R156 · p85-wrap"]
    R157["R157 · apc-emulator"]
    R158["R158 · patchbay"]
    R159["R159 · dsp-vm"]
    R160["R160 · sequencer"]
    R161["R161 · object-store"]
    R162["R162 · probe-hub"]
    R163["R163 · stack-boot"]
    R164["R164 · virtual-rig"]
    R165["R165 · mmedia"]
    R166["R166 · stack-boot"]
    R167["R167 · virtual-rig"]
    R168["R168 · usb-descriptors"]
    R169["R169 · apc-emulator"]
    R170["R170 · android"]
    R171["R171 · patchbay"]
    R172["R172 · android"]
    R173["R173 · android"]
    R174["R174 · android"]
    R175["R175 · android"]
    R176["R176 · android"]
    R177["R177 · stack-boot"]
    R178["R178 · virtual-rig"]
    R179["R179 · mmedia"]
    R180["R180 · apc-emulator"]
    R181["R181 · usb-descriptors"]
    R182["R182 · virtual-rig"]
    R183["R183 · mmedia"]
    R184["R184 · stack-boot"]
    R185["R185 · patchbay"]
    R186["R186 · apc-emulator"]
    R187["R187 · object-store"]
    R188["R188 · sequencer"]
    R189["R189 · mmedia"]
    R190["R190 · dsp-vm"]
    R191["R191 · virtual-rig"]
    R192["R192 · sequencer"]
    R193["R193 · mmedia"]
    R194["R194 · dsp-vm"]
    R195["R195 · apc-emulator"]
    R196["R196 · patchbay"]
    R197["R197 · object-store"]
    R198["R198 · usb-descriptors"]
    R199["R199 · virtual-rig"]
    R200["R200 · usb-descriptors"]
    R201["R201 · virtual-rig"]
    R202["R202 · mmedia"]
    R203["R203 · apc-emulator"]
    R32["R32 · usb-descriptors"]
    R03 --> R04
    R04 --> R05
    R04 --> R06
    R04 --> R07
    R05 --> R07
    R06 --> R07
    R07 --> R08
    R10 --> R11
    R12 --> R14
    R13 --> R14
    R13 --> R15
    R13 --> R17
    R16 --> R17
    R09 --> R20
    R02 --> R21
    R10 --> R21
    R02 --> R22
    R02 --> R23
    R24 --> R25
    R05 --> R27
    R02 --> R29
    R08 --> R29
    R18 --> R29
    R01 --> R30
    R09 --> R31
    R17 --> R35
    R35 --> R36
    R37 --> R38
    R38 --> R67
    R67 --> R71
    R71 --> R72
    R38 --> R39
    R67 --> R39
    R72 --> R39
    R39 --> R81
    R40 --> R41
    R40 --> R42
    R37 --> R42
    R07 --> R69
    R47 --> R69
    R40 --> R73
    R41 --> R73
    R43 --> R44
    R40 --> R44
    R41 --> R44
    R42 --> R44
    R73 --> R44
    R46 --> R47
    R37 --> R48
    R64 --> R82
    R47 --> R83
    R08 --> R84
    R43 --> R84
    R47 --> R84
    R66 --> R85
    R68 --> R85
    R07 --> R86
    R43 --> R86
    R06 --> R87
    R64 --> R87
    R79 --> R87
    R08 --> R88
    R43 --> R88
    R80 --> R88
    R10 --> R89
    R11 --> R89
    R46 --> R90
    R46 --> R91
    R65 --> R91
    R24 --> R92
    R47 --> R92
    R06 --> R93
    R07 --> R93
    R43 --> R93
    R68 --> R94
    R78 --> R94
    R74 --> R95
    R79 --> R96
    R02 --> R97
    R46 --> R98
    R98 --> R99
    R76 --> R99
    R77 --> R100
    R87 --> R100
    R96 --> R101
    R97 --> R101
    R94 --> R101
    R95 --> R102
    R96 --> R102
    R95 --> R103
    R98 --> R103
    R13 --> R103
    R95 --> R104
    R41 --> R104
    R95 --> R105
    R101 --> R105
    R83 --> R106
    R47 --> R106
    R07 --> R107
    R86 --> R107
    R101 --> R108
    R106 --> R108
    R95 --> R109
    R02 --> R109
    R97 --> R109
    R120 --> R109
    R95 --> R110
    R94 --> R110
    R110 --> R111
    R95 --> R112
    R102 --> R112
    R95 --> R113
    R34 --> R114
    R88 --> R114
    R90 --> R115
    R98 --> R115
    R89 --> R116
    R94 --> R116
    R75 --> R117
    R77 --> R117
    R28 --> R117
    R43 --> R118
    R86 --> R118
    R93 --> R118
    R22 --> R119
    R28 --> R119
    R02 --> R120
    R37 --> R120
    R81 --> R120
    R95 --> R121
    R114 --> R121
    R115 --> R121
    R95 --> R122
    R109 --> R122
    R127 --> R122
    R95 --> R123
    R104 --> R123
    R109 --> R123
    R117 --> R123
    R119 --> R123
    R95 --> R124
    R105 --> R124
    R116 --> R124
    R92 --> R125
    R106 --> R125
    R104 --> R126
    R19 --> R127
    R79 --> R127
    R88 --> R127
    R27 --> R128
    R99 --> R128
    R93 --> R129
    R107 --> R129
    R117 --> R130
    R95 --> R131
    R17 --> R132
    R18 --> R132
    R35 --> R132
    R36 --> R132
    R90 --> R132
    R91 --> R132
    R99 --> R132
    R95 --> R133
    R105 --> R133
    R132 --> R133
    R12 --> R134
    R14 --> R134
    R46 --> R134
    R76 --> R134
    R94 --> R135
    R105 --> R135
    R113 --> R135
    R95 --> R136
    R105 --> R136
    R134 --> R136
    R135 --> R136
    R88 --> R137
    R95 --> R137
    R137 --> R138
    R138 --> R139
    R134 --> R139
    R142 --> R139
    R103 --> R140
    R138 --> R140
    R142 --> R140
    R15 --> R141
    R25 --> R141
    R120 --> R141
    R134 --> R142
    R120 --> R143
    R127 --> R143
    R104 --> R144
    R117 --> R144
    R119 --> R144
    R120 --> R144
    R110 --> R145
    R111 --> R145
    R116 --> R145
    R88 --> R146
    R120 --> R146
    R139 --> R146
    R50 --> R51
    R49 --> R52
    R50 --> R52
    R52 --> R53
    R41 --> R53
    R44 --> R53
    R52 --> R54
    R46 --> R54
    R12 --> R76
    R46 --> R76
    R64 --> R76
    R54 --> R55
    R46 --> R55
    R43 --> R56
    R54 --> R56
    R55 --> R56
    R53 --> R56
    R19 --> R79
    R34 --> R79
    R50 --> R57
    R52 --> R57
    R57 --> R58
    R53 --> R59
    R57 --> R59
    R06 --> R75
    R37 --> R75
    R48 --> R75
    R75 --> R77
    R53 --> R60
    R57 --> R60
    R37 --> R60
    R31 --> R68
    R66 --> R68
    R46 --> R78
    R47 --> R78
    R65 --> R78
    R68 --> R78
    R76 --> R78
    R60 --> R61
    R47 --> R61
    R55 --> R61
    R68 --> R61
    R22 --> R70
    R37 --> R70
    R38 --> R70
    R53 --> R62
    R44 --> R63
    R56 --> R63
    R58 --> R63
    R59 --> R63
    R60 --> R63
    R62 --> R63
    R61 --> R63
    R48 --> R63
    R16 --> R64
    R46 --> R65
    R31 --> R66
    R08 --> R80
    R101 --> R147
    R105 --> R147
    R64 --> R148
    R146 --> R149
    R147 --> R150
    R87 --> R151
    R94 --> R152
    R94 --> R153
    R153 --> R154
    R153 --> R155
    R155 --> R156
    R152 --> R157
    R150 --> R157
    R151 --> R158
    R148 --> R159
    R141 --> R160
    R140 --> R161
    R142 --> R161
    R146 --> R162
    R147 --> R162
    R158 --> R163
    R156 --> R164
    R157 --> R164
    R158 --> R164
    R159 --> R164
    R160 --> R164
    R161 --> R164
    R149 --> R165
    R162 --> R165
    R163 --> R165
    R164 --> R165
    R163 --> R166
    R164 --> R166
    R164 --> R167
    R11 --> R167
    R164 --> R168
    R08 --> R168
    R162 --> R169
    R164 --> R169
    R164 --> R170
    R154 --> R170
    R165 --> R171
    R166 --> R171
    R167 --> R171
    R168 --> R171
    R169 --> R171
    R170 --> R171
    R154 --> R172
    R170 --> R172
    R172 --> R173
    R173 --> R174
    R174 --> R175
    R175 --> R176
    R166 --> R177
    R176 --> R177
    R171 --> R178
    R176 --> R178
    R165 --> R179
    R166 --> R179
    R176 --> R179
    R169 --> R180
    R178 --> R180
    R168 --> R181
    R178 --> R181
    R167 --> R182
    R178 --> R182
    R178 --> R183
    R179 --> R183
    R177 --> R184
    R178 --> R184
    R179 --> R184
    R180 --> R185
    R181 --> R185
    R182 --> R185
    R183 --> R185
    R184 --> R185
    R180 --> R186
    R187 --> R191
    R188 --> R191
    R189 --> R191
    R190 --> R191
    R188 --> R192
    R189 --> R192
    R187 --> R193
    R189 --> R193
    R190 --> R194
    R187 --> R195
    R188 --> R196
    R189 --> R196
    R191 --> R197
    R192 --> R197
    R193 --> R197
    R194 --> R197
    R196 --> R197
    R195 --> R198
    R197 --> R198
    R198 --> R199
    R199 --> R200
    R199 --> R201
    R199 --> R202
    R199 --> R203
    R11 --> R32
    R14 --> R32
    R15 --> R32
    R17 --> R32
    R19 --> R32
    R20 --> R32
    R21 --> R32
    R22 --> R32
    R23 --> R32
    R25 --> R32
    R26 --> R32
    R27 --> R32
    R28 --> R32
    R29 --> R32
    R30 --> R32
    R31 --> R32
    R33 --> R32
    R34 --> R32
    R35 --> R32
    R36 --> R32
    R39 --> R32
    R45 --> R32
    R51 --> R32
    R63 --> R32
    R64 --> R32
    R65 --> R32
    R66 --> R32
    R69 --> R32
    R70 --> R32
    R74 --> R32
    R75 --> R32
    R76 --> R32
    R77 --> R32
    R78 --> R32
    R79 --> R32
    R80 --> R32
    R81 --> R32
    R82 --> R32
    R83 --> R32
    R84 --> R32
    R85 --> R32
    R86 --> R32
    R87 --> R32
    R88 --> R32
    R89 --> R32
    R90 --> R32
    R91 --> R32
    R92 --> R32
    R93 --> R32
    R94 --> R32
    R95 --> R32
    R96 --> R32
    R97 --> R32
    R98 --> R32
    R99 --> R32
    R100 --> R32
    R101 --> R32
    R102 --> R32
    R103 --> R32
    R104 --> R32
    R105 --> R32
    R106 --> R32
    R107 --> R32
    R108 --> R32
    R109 --> R32
    R110 --> R32
    R111 --> R32
    R112 --> R32
    R113 --> R32
    R114 --> R32
    R115 --> R32
    R116 --> R32
    R117 --> R32
    R118 --> R32
    R119 --> R32
    R120 --> R32
    R121 --> R32
    R122 --> R32
    R123 --> R32
    R124 --> R32
    R125 --> R32
    R126 --> R32
    R127 --> R32
    R128 --> R32
    R129 --> R32
    R130 --> R32
    R131 --> R32
    R132 --> R32
    R133 --> R32
    R134 --> R32
    R135 --> R32
    R136 --> R32
    R137 --> R32
    R138 --> R32
    R139 --> R32
    R140 --> R32
    R141 --> R32
    R142 --> R32
    R143 --> R32
    R144 --> R32
    R145 --> R32
    R146 --> R32
    R171 --> R32
    R185 --> R32
    R186 --> R32
    R200 --> R32
    R201 --> R32
    R202 --> R32
    R203 --> R32
```

| Round | Requires | Helpful | Required by | Also helps |
|---|---|---|---|---|
| R01 Hear each speaker through both microphones | — | R26 | R30 | R02 R19 R27 R95 |
| R02 Play one phrase around three physical boards | — | R01 R26 | R21 R22 R23 R29 R97 R109 R120 | R05 R06 R15 R16 R19 R33 R37 |
| R03 Make the jump itself playable | — | R26 | R04 | R24 |
| R04 Put program, route and automation cues on the score | R03 | R24 | R05 R06 R07 | R18 |
| R05 Let one curve play several controls | R04 | R02 R26 | R07 R27 | R06 R14 R15 R22 R24 |
| R06 Change the wiring on a beat | R04 | R02 R05 | R07 R87 R93 R75 | R23 R89 R92 |
| R07 Let the setup script finish | R04 R05 R06 | R12 | R08 R69 R86 R93 R107 | — |
| R08 Give every Studio performance one lifecycle | R07 | R09 R18 | R29 R84 R88 R80 R168 | R25 R34 R46 R115 R146 |
| R09 Embed an APC Key 25 anywhere | — | R19 | R20 R31 | R08 R10 R11 R21 R115 |
| R10 Patch separate browser tabs together | — | R09 | R11 R21 R89 | R20 |
| R11 Extend the same ports beyond one browser | R10 | R09 R19 | R89 R167 R32 | R29 |
| R12 Play a SoundFont and a Decent Sampler preset as instruments | — | R13 R16 | R14 R134 R76 | R07 R17 R25 R27 R46 R103 R135 |
| R13 Find out how many simultaneous reads the card sustains | — | R26 | R14 R15 R17 R103 | R12 R28 R34 R137 R138 |
| R14 Play a palette larger than RAM from SD | R12 R13 | R05 R15 R28 | R134 R32 | R29 R137 R139 |
| R15 Turn SD into a tape machine | R13 | R02 R05 | R141 R32 | R14 |
| R16 Price the VM, native kernels and memory placement | — | R02 R26 | R17 R64 | R12 R18 R22 R28 R35 R36 |
| R17 Load a native instrument from the card | R13 R16 | R12 R18 | R35 R132 R32 | R36 |
| R18 Edit a running instrument or effect | — | R04 R16 | R29 R132 | R08 R17 R28 |
| R19 Play the second Zero as an external synth | — | R02 R01 | R127 R79 R32 | R09 R11 R20 R34 R45 R88 R112 |
| R20 Compare virtual and physical APC feedback | R09 | R19 R10 | R32 | R21 R45 R85 R97 R68 |
| R21 Rehearse the physical stack in WASM | R02 R10 | R09 R20 R23 | R32 | — |
| R22 Spread one instrument over several boards | R02 | R05 R16 R28 | R119 R70 R32 | R33 |
| R23 Lose an effect and keep playing | R02 | R06 R28 | R32 | R21 R29 R104 |
| R24 Keep the last eight bars | — | R03 R05 | R25 R92 | R04 R29 |
| R25 Render a take away from the rig | R24 | R12 R08 | R141 R32 | — |
| R26 Inspect any signal along a route | — | — | R32 | R01 R02 R03 R05 R13 R16 |
| R27 Play one instrument with another | R05 | R01 R12 | R128 R32 | — |
| R28 Show why a patch fits | — | R13 R16 R18 | R117 R119 R32 | R14 R22 R23 R35 R70 |
| R29 Play one complete concert without a browser | R02 R08 R18 | R11 R14 R23 R24 | R32 | R37 |
| R30 Recheck the four acoustic paths in a quiet room | R01 | — | R32 | — |
| R31 Switch APC surface pages while playing | R09 | — | R68 R66 R32 | — |
| R33 Compare a real USB-only RP2350 with the RP2040 | — | R22 R02 | R32 | R36 R137 R50 R80 |
| R34 Serve Studio from external storage and measure the flash saved | — | R13 R19 R08 | R114 R79 R32 | R90 |
| R35 Share native instrument pieces in a 64-page SRAM pool | R17 | R16 R28 | R36 R132 R32 | — |
| R36 Time the shared instrument pool on a physical RP2350 | R35 | R16 R17 R33 | R132 R32 | R50 |
| R37 Rehearse three TDM senders on separate wires | — | R02 R29 | R38 R42 R48 R120 R75 R60 R70 | — |
| R38 Measure pin release during faults, resets and clock loss | R37 | — | R67 R39 R70 | — |
| R67 Acknowledge TDM ownership changes and stop on loss of sync | R38 | — | R71 R39 | — |
| R71 Prepare the rotating YD logic analyser offline | R67 | — | R72 | — |
| R72 Rotate the logic analyser across the three YDs | R71 | — | R39 | — |
| R39 Share one TDM data wire across three YDs after three high-impedance checks | R38 R67 R72 | — | R81 R32 | — |
| R81 Group PCM16 by writer and tighten the three TDM handoffs | R39 | — | R120 R32 | — |
| R40 Update YD B over probe UART and prove rollback | — | — | R41 R42 R73 R44 | — |
| R41 Send the same update over I²C | R40 | — | R73 R44 R104 R53 | — |
| R42 Transfer firmware over TDM using dedicated lanes | R40 R37 | — | R44 | — |
| R69 Rehearse the three Lua consoles and settings offline | R07 R47 | — | R32 | R43 R86 |
| R43 Test independent Lua shells over USB and both UARTs | — | R69 | R44 R84 R86 R88 R93 R118 R56 | R80 |
| R73 Transfer the Studio-sized sampler to YD B over UART | R40 R41 | — | R44 | R80 |
| R44 Run all three updates from Lua and test recovery | R43 R40 R41 R42 R73 | — | R53 R63 | R104 |
| R45 Time real APC notes to Studio Zero’s digital audio return | — | R19 R20 | R32 | R84 R85 R95 R96 R102 R112 |
| R46 Build a portable song, sample, instrument and script pack | — | R12 R08 | R47 R90 R91 R98 R134 R54 R76 R55 R78 R65 | R83 |
| R47 Test clock, transport, both recording starts and Keep 8 | R46 | — | R69 R83 R84 R92 R106 R78 R61 | R91 R68 |
| R48 Rehearse lost frames, stale routes and held notes in WASM | R37 | — | R75 R63 | R108 |
| R82 Measure Soft Keys and Duo on one YD | R64 | R76 | R32 | R83 R99 R55 |
| R83 Compare NIGHT 8 timing on a YD with the R47 replay | R47 | R46 R82 | R106 R32 | R84 R92 R63 |
| R84 Check live Studio settings and playback through a disconnect on A | R08 R43 R47 | R83 R45 | R32 | R88 R93 R63 |
| R85 Try Files and page changes on the real APC without an OLED | R66 R68 | R20 R45 R78 | R32 | R94 R96 R101 R102 R106 R113 R61 |
| R86 Swap Lua surfaces while the music keeps playing | R07 R43 | R69 R68 | R107 R118 R32 | R93 R94 |
| R87 Play a stock board from a MIDI keyboard with no setup | R06 R64 R79 | R75 R77 | R100 R151 R32 | — |
| R88 Fit a selectable one-synth USB profile beside Studio | R08 R43 R80 | R19 R84 | R114 R127 R137 R146 R32 | — |
| R89 Change the patchbay view without changing the music | R10 R11 | R06 R75 | R116 R32 | — |
| R90 Carry an instrument and its editors in one folder | R46 | R34 R68 R76 | R115 R132 R32 | R91 R94 R98 |
| R91 Save a complete performance and restore just the song | R46 R65 | R47 R90 | R132 R32 | R103 R114 |
| R92 Recover a phrase from a routed MIDI Memory input | R24 R47 | R06 R83 | R125 R32 | R106 |
| R93 Compare a routing snapshot with an ordered Lua macro | R06 R07 R43 | R86 R75 R84 | R118 R129 R32 | R107 |
| R94 Control one instrument from three independent surfaces | R68 R78 | R85 R86 R90 | R101 R110 R116 R135 R152 R153 R32 | R99 R115 R118 |
| R74 Build and rehearse the four-port probe offline | — | — | R95 R32 | R49 |
| R95 Check each fitted R9 peripheral separately, speaker first | R74 | R01 R45 | R102 R103 R104 R105 R109 R110 R112 R113 R121 R122 R123 R124 R131 R133 R136 R137 R32 | R111 |
| R96 Give APC Live a session-aware host on Alpha | R79 | R45 R85 | R101 R102 R32 | R100 R110 |
| R97 Make the one speaker a bounded mono output | R02 | R20 | R101 R109 R32 | R110 R120 |
| R98 Make a small original NIGHT 8 sample bank | R46 | R78 R90 | R99 R103 R115 R32 | R105 R110 R134 |
| R99 Layer the sampled Reed attack over a living voice | R98 R76 | R94 R82 | R128 R132 R32 | R100 R101 R105 R108 R110 R119 |
| R100 Keep the backing band playing when the keyboard leaves | R77 R87 | R96 R99 | R32 | R101 R110 R117 |
| R101 Build one portable APC Live instrument before adding extras | R96 R97 R94 | R100 R99 R85 | R105 R108 R147 R32 | R102 R110 R113 R132 |
| R102 Send a simulated performance through the real black hub | R95 R96 | R101 R85 R45 | R112 R32 | R105 R110 R133 R136 |
| R103 Load the concert bank from Alpha’s real microSD | R95 R98 R13 | R12 R91 | R140 R32 | R105 R110 R112 R114 R121 R133 R136 R138 |
| R104 Let compute-only Delta compose the next bar | R95 R41 | R44 R23 | R123 R126 R144 R32 | R105 R108 R109 R110 R119 R125 R146 |
| R105 Put the first playable concert on the panel | R95 R101 | R102 R98 R99 R103 R104 R106 R113 | R124 R133 R135 R136 R147 R32 | R109 R110 |
| R106 Record and play an eight-bar concert rehearsal | R83 R47 | R92 R85 | R108 R125 R32 | R105 R107 R110 R126 |
| R107 Turn Afterglow into a second playable scene set | R07 R86 | R93 R106 | R129 R32 | R110 R125 R135 R141 |
| R108 Compare the real player with a repeatable digital rehearsal | R101 R106 | R48 R99 R104 | R32 | R110 R111 |
| R109 Check the three fixed audio lanes on the rebuilt stack | R95 R02 R97 R120 | R104 R105 | R122 R123 R32 | — |
| R110 Install the best verified standalone performance for travel | R95 R94 | R101 R105 R96 R97 R100 R102 R98 R99 R103 R104 R106 R107 R108 R112 R113 R121 R122 R123 R124 R133 R134 R135 R136 | R111 R145 R32 | R146 |
| R111 Check the installed travel build without replacing it | R110 | R95 R108 R136 | R145 R32 | — |
| R112 Measure the USB sound card beside MIDI traffic | R95 R102 | R19 R45 R103 | R32 | R110 R133 R136 R140 R142 |
| R113 Show the player what is ready without a laptop | R95 | R85 R101 | R135 R32 | R105 R110 R134 |
| R114 Expose two independent read-only drives on Alpha | R34 R88 | R91 R103 | R121 R32 | — |
| R115 Carry a playable offline studio on the card | R90 R98 | R09 R08 R94 | R121 R32 | R116 |
| R116 Play locally, follow Alpha or edit from one browser | R89 R94 | R115 R117 R118 | R124 R145 R32 | R121 R123 |
| R117 Move instruments and effects while a chord rings | R75 R77 R28 | R100 R119 | R123 R130 R144 R32 | R116 R118 R119 R122 R127 R141 |
| R118 Give the browser a live musical console over Alpha USB | R43 R86 R93 | R94 R117 | R32 | R116 R123 R124 R129 |
| R119 Give Bravo a voice and Charlie a room | R22 R28 | R99 R117 R104 | R123 R144 R32 | R117 R120 R130 |
| R120 Prepare one inter-board transport for the rack and the bridge | R02 R37 R81 | R97 R119 R127 | R109 R141 R143 R144 R146 R32 | R126 R127 |
| R121 Open the actual SD studio through Alpha’s two read-only drives | R95 R114 R115 | R103 R116 | R32 | R110 R124 R146 |
| R122 Exchange stereo and MIDI through Alpha and Charlie | R95 R109 R127 | R143 R117 R125 | R32 | R110 |
| R123 Run a browser-directed quartet on the physical boards | R95 R104 R109 R117 R119 | R144 R116 R118 R126 | R32 | R110 R124 |
| R124 Join the stage from a browser and walk away while it plays | R95 R105 R116 | R145 R118 R121 R123 | R32 | R110 |
| R125 Play back the hesitation and trade stereo answers | R92 R106 | R107 R104 | R32 | R122 R126 R128 R129 R130 |
| R126 Have Delta answer the gaps it hears | R104 | R106 R120 R125 | R32 | R123 R128 |
| R127 Prepare two native USB clients and a measured bridge | R19 R79 R88 | R120 R117 | R122 R143 R32 | R120 |
| R128 Let a drum change the colour of a held chord | R27 R99 | R125 R126 | R32 | — |
| R129 Teach the band a gesture, then close the laptop | R93 R107 | R118 R125 | R32 | — |
| R130 Play only the reflections of a chord | R117 | R119 R125 | R32 | — |
| R131 Recheck the affected paths after a wiring change | R95 | — | R32 | — |
| R132 Play a library of native instruments larger than the live pool | R17 R18 R35 R36 R90 R91 R99 | R76 R101 | R133 R32 | — |
| R133 Change native instruments on Alpha during a performance | R95 R105 R132 | R103 R102 R112 | R32 | R110 |
| R134 Turn a USB library into playable SoundFont and Decent Sampler presets | R12 R14 R46 R76 | R98 R113 | R136 R139 R142 R32 | R110 R138 R140 R146 |
| R135 Browse and play USB instruments from the APC and OLED | R94 R105 R113 | R12 R76 R107 | R136 R32 | R110 |
| R136 Play both sample formats live from the real USB stick | R95 R105 R134 R135 | R103 R102 R112 | R32 | R110 R111 R139 R140 R142 |
| R137 Prove remote reflashing and read the PiZero card while Jill is present | R88 R95 | R13 R14 R33 | R138 R32 | — |
| R138 Use a shared file API to read and save on PiZero microSD | R137 | R13 R65 R103 R134 | R139 R140 R32 | R141 R142 |
| R139 Play sampled instruments over one USB cable and measure PiZero SD polyphony | R138 R134 R142 | R14 R136 | R146 R32 | R140 |
| R140 Compare file operations and sustained sampler polyphony on Alpha USB and PiZero SD | R103 R138 R142 | R112 R134 R136 R139 | R161 R32 | R141 |
| R141 Turn a live performance into tape and play the next instrument | R15 R25 R120 | R117 R107 R138 R140 | R160 R32 | — |
| R142 Prepare higher octaves so long samples keep playing | R134 | R112 R138 R136 | R139 R140 R161 R32 | R146 |
| R143 Prepare the two USB clients and board builds for R122 | R120 R127 | — | R32 | R122 |
| R144 Prepare the quartet and allocation controls for R123 | R104 R117 R119 R120 | — | R32 | R123 |
| R145 Prepare a browser performance session for R124 | R110 R111 R116 | — | R32 | R124 |
| R146 Perform from a single Waveshare RP2040-PiZero with the full USB profile and selectable board roles | R88 R120 R139 | R08 R104 R110 R121 R134 R142 | R149 R162 R32 | — |
| R49 Qualify four matching ports on a spare probe | — | R74 | R52 | — |
| R50 Test WeAct native USB, PIO host, jumper and recovery | — | R33 R36 | R51 R52 R57 | — |
| R51 Swap roles on a separate rig. Native host, PIO MIDI and serial | R50 | — | R32 | — |
| R52 Commission the breadboard rig, peripherals and four probe ports | R49 R50 | — | R53 R54 R57 | — |
| R53 Discover, silence and update a compute Zero without USB | R52 R41 R44 | — | R56 R59 R60 R62 | — |
| R54 Load and save SD performances, test boot choice and recovery | R52 R46 | R65 | R55 R56 | — |
| R76 Switch between the starter synth and sampled instruments offline | R12 R46 R64 | — | R99 R134 R78 R32 | R82 R90 R132 R135 R55 |
| R55 Play SoundFont and Decent Sampler alongside the starter synth | R54 R46 | R64 R76 R82 | R56 R61 | — |
| R56 Control the rig and run real SD scripts from Lua | R43 R54 R55 R53 | — | R63 | — |
| R79 Discover a changing USB rig and allocate streams offline | R19 R34 | — | R87 R96 R127 R32 | R57 |
| R57 Discover arbitrary USB devices and open streams on demand | R50 R52 | R79 | R58 R59 R60 | — |
| R58 Compare USB audio paths and run two audio devices together | R57 | — | R63 | — |
| R59 Bridge MIDI and audio between two computers | R53 R57 | — | R63 | — |
| R75 Rehearse USB and TDM route changes in the patchbay | R06 R37 R48 | — | R117 R77 R32 | R87 R89 R93 R60 |
| R77 Keep note releases in order during route changes | R75 | — | R100 R117 R32 | R87 R60 |
| R60 Switch between USB and TDM without doubling notes | R53 R57 R37 | R75 R77 | R61 R63 | — |
| R68 Redesign APC page selection and controls across pages | R31 R66 | R20 R47 | R85 R94 R78 R61 | R86 R90 |
| R78 Play and recall a sampled set on the virtual APC | R46 R47 R65 R68 R76 | — | R94 R32 | R85 R98 R61 |
| R61 Play, edit, name and recall a set from the APC and OLED | R60 R47 R55 R68 | R66 R78 R85 | R63 | — |
| R70 Model compute and codec capacity on the existing data lines | R22 R37 R38 | R28 | R32 | R62 |
| R62 Measure scaling from one to five compute Zeros | R53 | R70 | R63 | — |
| R63 Qualify one release across both chips and optional hardware | R44 R56 R58 R59 R60 R62 R61 R48 | R83 R84 | R32 | — |
| R64 Compare the two starter sine instruments offline | R16 | — | R82 R87 R76 R148 R32 | R55 |
| R65 Rehearse Save As and boot selection on disposable files | R46 | — | R91 R78 R32 | R138 R54 |
| R66 Try Files and the 40-pad keyboard in the emulator | R31 | — | R85 R68 R32 | R61 |
| R80 Give Jill a playable WeAct RP2350B Studio with USB serial and UART updates | R08 | R33 R43 R73 | R88 R32 | — |
| R147 Route MIDI channels in the Linux travel player | R101 R105 | — | R150 R162 | — |
| R148 Configure instrument loading and voice sharing | R64 | — | R159 | — |
| R149 Split keys and pads on the Waveshare travel firmware | R146 | — | R165 | — |
| R150 Keep APC key gestures with the travel channel split | R147 | — | R157 | — |
| R151 Verify the two external channel maps and MIDI Thru | R87 | — | R158 | — |
| R152 Build the P85 Wrap keyboard lab and shared key lights | R94 | — | R157 | — |
| R153 Play the piano through pedal gestures and recall a controller profile | R94 | — | R154 R155 | — |
| R154 Verify standalone Pocket and APC on Android | R153 | — | R170 R172 | — |
| R155 Complete the P85 Wrap performance interface | R153 | — | R156 | — |
| R156 Take the complete P85 performance surface onto the portable player | R155 | — | R164 | — |
| R157 Share the current APC controls and feedback on every player | R152 R150 | — | R164 | — |
| R158 Discover and patch physical and simulated devices through the same graph | R151 | — | R163 R164 | — |
| R159 Run native and VM instruments and effects from one dynamic rack | R148 | — | R164 | — |
| R160 Sequence, record, loop and overdub a portable performance | R141 | — | R164 | — |
| R161 Load the same project and samples from any available storage | R140 R142 | — | R164 | — |
| R162 Play and navigate from the Waveshare LCD HAT | R146 R147 | — | R165 R169 | — |
| R163 Make the four RP boards host and discover external gear | R158 | — | R165 R166 | — |
| R164 Assemble one portable miniMIDI player and reference performance | R156 R157 R158 R159 R160 R161 | — | R165 R166 R167 R168 R169 R170 | — |
| R165 Ship Waveshare RP2040-PiZero with the common player and HAT | R149 R162 R163 R164 | — | R171 R179 | — |
| R166 Ship WeAct RP2350B, RP2040-Zero and YD-RP2040 builds | R163 R164 | — | R171 R177 R179 | — |
| R167 Play the shared performance across the WebSocket MIDI Room | R164 R11 | — | R171 R182 | — |
| R168 Bring the shared player and surfaces to miniMIDI Studio | R164 R08 | — | R171 R181 | — |
| R169 Ship the same headless performance on Linux Zero and Zero 2 W | R162 R164 | — | R171 R180 | — |
| R170 Ship native Android with the full portable performance | R164 R154 | — | R171 R172 | — |
| R171 Verify the nine releases against one performance | R165 R166 R167 R168 R169 R170 | — | R178 R32 | — |
| R172 Consolidate Pocket and Crossing into one Android app | R154 R170 | — | R173 | — |
| R173 Bring Pocket instruments, drums and songs into one Android release | R172 | — | R174 | — |
| R174 Edit drum levels, stop service and load built-ins from Files and APC | R173 | — | R175 | — |
| R175 Balance mobile drums and bundle full General MIDI SoundFont | R174 | — | R176 | — |
| R176 Restore current song and mix instrument choices in Files | R175 | — | R177 R178 R179 | — |
| R177 Run a headless Waveshare RP2350-USB-C with the red hub | R166 R176 | — | R184 | — |
| R178 Extract the portable Crossing 1.5 player and replay | R171 R176 | — | R180 R181 R182 R183 R184 | — |
| R179 Prepare constrained media and writable takes for Crossing 1.5 | R165 R166 R176 | — | R183 R184 | — |
| R180 Refresh Linux Zero and Zero 2 W from Android 1.5 | R169 R178 | — | R185 R186 | — |
| R181 Refresh Studio from Android 1.5 | R168 R178 | — | R185 | — |
| R182 Refresh WebSocket MIDI Room from Android 1.5 | R167 R178 | — | R185 | — |
| R183 Refresh the four existing RP releases from Android 1.5 | R178 R179 | — | R185 | — |
| R184 Finish the Waveshare headless Crossing 1.5 release | R177 R178 R179 | — | R185 | — |
| R185 Compare ten Crossing 1.5 targets with the Android reference | R180 R181 R182 R183 R184 | — | R32 | — |
| R186 Recover the Linux Zero image and boot straight into headless play | R180 | — | R32 | — |
| R187 Preserve both SD Pack trees | — | — | R191 R193 R195 | — |
| R188 Read and edit Tracks sessions | — | — | R191 R192 R196 | — |
| R189 Read and edit Rhythm sessions | — | — | R191 R192 R193 R196 | — |
| R190 Map Tracks patch banks | — | — | R191 R194 | — |
| R191 Prove native Pack edits and audition a pattern | R187 R188 R189 R190 | — | R197 | — |
| R192 Play both profiles on the shared sequencer | R188 R189 | — | R197 | — |
| R193 Play native samples and prepare portable kits | R187 R189 | — | R197 | — |
| R194 Render representative Tracks patches | R190 | — | R197 | — |
| R195 Use Circuit as controller and sequencer | R187 | — | R198 | — |
| R196 Compare mixer and effect behaviour | R188 R189 | — | R197 | — |
| R197 Exchange projects across all six directions | R191 R192 R193 R194 R196 | — | R198 | — |
| R198 Play and edit in three Studio modes | R195 R197 | — | R199 | — |
| R199 Audit interoperability and publish a local review index | R198 | — | R200 R201 R202 R203 | — |
| R200 Correct Circuit Studio sample retriggers | R199 | — | R32 | — |
| R201 Clarify Circuit showcase imports | R199 | — | R32 | — |
| R202 Open original Circuit ZIPs in Recorder | R199 | — | R32 | — |
| R203 Open original Circuit ZIPs in Circuit Duet | R199 | — | R32 | — |
| R32 Play the whole rig from the APC without a computer | R11 R14 R15 R17 R19 R20 R21 R22 R23 R25 R26 R27 R28 R29 R30 R31 R33 R34 R35 R36 R39 R45 R51 R63 R64 R65 R66 R69 R70 R74 R75 R76 R77 R78 R79 R80 R81 R82 R83 R84 R85 R86 R87 R88 R89 R90 R91 R92 R93 R94 R95 R96 R97 R98 R99 R100 R101 R102 R103 R104 R105 R106 R107 R108 R109 R110 R111 R112 R113 R114 R115 R116 R117 R118 R119 R120 R121 R122 R123 R124 R125 R126 R127 R128 R129 R130 R131 R132 R133 R134 R135 R136 R137 R138 R139 R140 R141 R142 R143 R144 R145 R146 R171 R185 R186 R200 R201 R202 R203 | — | — | — |
