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
    R204["R204 · probe-hub"]
    R205["R205 · stack-boot"]
    R206["R206 · sequencer"]
    R207["R207 · audio-buffers"]
    R208["R208 · dsp-vm"]
    R209["R209 · usb-descriptors"]
    R210["R210 · probe-hub"]
    R211["R211 · apc-emulator"]
    R212["R212 · stack-boot"]
    R213["R213 · dsp-vm"]
    R214["R214 · virtual-rig"]
    R215["R215 · object-store"]
    R216["R216 · stack-boot"]
    R217["R217 · stack-boot"]
    R218["R218 · probe-hub"]
    R219["R219 · audio-buffers"]
    R220["R220 · apc-emulator"]
    R221["R221 · apc-emulator"]
    R222["R222 · probe-hub"]
    R223["R223 · patchbay"]
    R224["R224 · dsp-vm"]
    R225["R225 · dsp-vm"]
    R226["R226 · patchbay"]
    R227["R227 · dsp-vm"]
    R228["R228 · sequencer"]
    R229["R229 · dsp-vm"]
    R230["R230 · dsp-vm"]
    R231["R231 · probe-hub"]
    R232["R232 · sequencer"]
    R233["R233 · dsp-vm"]
    R234["R234 · dsp-vm"]
    R235["R235 · probe-hub"]
    R236["R236 · stack-boot"]
    R237["R237 · audio-buffers"]
    R238["R238 · object-store"]
    R239["R239 · apc-emulator"]
    R240["R240 · virtual-rig"]
    R241["R241 · mmedia"]
    R242["R242 · sequencer"]
    R243["R243 · sequencer"]
    R244["R244 · sequencer"]
    R245["R245 · dsp-vm"]
    R246["R246 · dsp-vm"]
    R247["R247 · dsp-vm"]
    R248["R248 · dsp-vm"]
    R249["R249 · dsp-vm"]
    R250["R250 · dsp-vm"]
    R251["R251 · dsp-vm"]
    R252["R252 · dsp-vm"]
    R253["R253 · stack-boot"]
    R254["R254 · stack-boot"]
    R255["R255 · stack-boot"]
    R256["R256 · apc-emulator"]
    R257["R257 · p85-wrap"]
    R258["R258 · virtual-rig"]
    R259["R259 · probe-hub"]
    R260["R260 · lua-runtime"]
    R261["R261 · lua-runtime"]
    R262["R262 · sequencer"]
    R263["R263 · mmedia"]
    R264["R264 · object-store"]
    R265["R265 · dsp-vm"]
    R266["R266 · dsp-vm"]
    R267["R267 · dsp-vm"]
    R268["R268 · virtual-rig"]
    R269["R269 · object-store"]
    R270["R270 · virtual-rig"]
    R271["R271 · probe-hub"]
    R272["R272 · mmedia"]
    R273["R273 · object-store"]
    R274["R274 · virtual-rig"]
    R275["R275 · audio-buffers"]
    R276["R276 · usb-descriptors"]
    R277["R277 · usb-descriptors"]
    R278["R278 · audio-buffers"]
    R279["R279 · object-store"]
    R280["R280 · audio-buffers"]
    R281["R281 · stack-boot"]
    R282["R282 · virtual-rig"]
    R283["R283 · virtual-rig"]
    R284["R284 · probe-hub"]
    R285["R285 · contract-architect"]
    R286["R286 · planner-reviewer"]
    R287["R287 · runtime-reviewer"]
    R288["R288 · contract-architect"]
    R289["R289 · planner-reviewer"]
    R290["R290 · runtime-reviewer"]
    R291["R291 · contract-architect"]
    R292["R292 · contract-architect"]
    R293["R293 · planner-reviewer"]
    R294["R294 · runtime-reviewer"]
    R295["R295 · contract-architect"]
    R296["R296 · planner-reviewer"]
    R297["R297 · runtime-reviewer"]
    R298["R298 · contract-architect"]
    R299["R299 · contract-architect"]
    R300["R300 · planner-reviewer"]
    R301["R301 · runtime-reviewer"]
    R302["R302 · contract-architect"]
    R303["R303 · planner-reviewer"]
    R304["R304 · runtime-reviewer"]
    R305["R305 · contract-architect"]
    R306["R306 · contract-architect"]
    R307["R307 · planner-reviewer"]
    R308["R308 · runtime-reviewer"]
    R309["R309 · contract-architect"]
    R310["R310 · planner-reviewer"]
    R311["R311 · runtime-reviewer"]
    R312["R312 · contract-architect"]
    R313["R313 · contract-architect"]
    R314["R314 · planner-reviewer"]
    R315["R315 · runtime-reviewer"]
    R316["R316 · contract-architect"]
    R317["R317 · planner-reviewer"]
    R318["R318 · runtime-reviewer"]
    R319["R319 · contract-architect"]
    R320["R320 · contract-architect"]
    R321["R321 · planner-reviewer"]
    R322["R322 · runtime-reviewer"]
    R323["R323 · contract-architect"]
    R324["R324 · planner-reviewer"]
    R325["R325 · runtime-reviewer"]
    R326["R326 · contract-architect"]
    R327["R327 · contract-architect"]
    R328["R328 · planner-reviewer"]
    R329["R329 · runtime-reviewer"]
    R330["R330 · contract-architect"]
    R331["R331 · planner-reviewer"]
    R332["R332 · runtime-reviewer"]
    R333["R333 · contract-architect"]
    R334["R334 · contract-architect"]
    R335["R335 · planner-reviewer"]
    R336["R336 · runtime-reviewer"]
    R337["R337 · contract-architect"]
    R338["R338 · planner-reviewer"]
    R339["R339 · runtime-reviewer"]
    R340["R340 · contract-architect"]
    R341["R341 · contract-architect"]
    R342["R342 · planner-reviewer"]
    R343["R343 · runtime-reviewer"]
    R344["R344 · contract-architect"]
    R345["R345 · planner-reviewer"]
    R346["R346 · runtime-reviewer"]
    R347["R347 · contract-architect"]
    R348["R348 · contract-architect"]
    R349["R349 · planner-reviewer"]
    R350["R350 · runtime-reviewer"]
    R351["R351 · contract-architect"]
    R352["R352 · planner-reviewer"]
    R353["R353 · runtime-reviewer"]
    R354["R354 · contract-architect"]
    R355["R355 · contract-architect"]
    R356["R356 · planner-reviewer"]
    R357["R357 · runtime-reviewer"]
    R358["R358 · contract-architect"]
    R359["R359 · planner-reviewer"]
    R360["R360 · runtime-reviewer"]
    R361["R361 · contract-architect"]
    R362["R362 · contract-architect"]
    R363["R363 · planner-reviewer"]
    R364["R364 · runtime-reviewer"]
    R365["R365 · contract-architect"]
    R366["R366 · planner-reviewer"]
    R367["R367 · runtime-reviewer"]
    R368["R368 · contract-architect"]
    R369["R369 · audio-buffers"]
    R370["R370 · dsp-vm"]
    R371["R371 · sequencer"]
    R372["R372 · object-store"]
    R373["R373 · object-store"]
    R374["R374 · lua-runtime"]
    R375["R375 · audio-buffers"]
    R376["R376 · virtual-rig"]
    R377["R377 · contract-architect"]
    R378["R378 · planner-reviewer"]
    R379["R379 · runtime-reviewer"]
    R380["R380 · contract-architect"]
    R381["R381 · planner-reviewer"]
    R382["R382 · runtime-reviewer"]
    R383["R383 · contract-architect"]
    R469["R469 · contract-architect"]
    R384["R384 · contract-architect"]
    R385["R385 · planner-reviewer"]
    R386["R386 · runtime-reviewer"]
    R387["R387 · contract-architect"]
    R388["R388 · planner-reviewer"]
    R389["R389 · runtime-reviewer"]
    R390["R390 · contract-architect"]
    R391["R391 · contract-architect"]
    R392["R392 · planner-reviewer"]
    R393["R393 · runtime-reviewer"]
    R394["R394 · contract-architect"]
    R395["R395 · planner-reviewer"]
    R396["R396 · runtime-reviewer"]
    R397["R397 · contract-architect"]
    R398["R398 · contract-architect"]
    R399["R399 · planner-reviewer"]
    R400["R400 · runtime-reviewer"]
    R401["R401 · contract-architect"]
    R402["R402 · planner-reviewer"]
    R403["R403 · runtime-reviewer"]
    R404["R404 · contract-architect"]
    R405["R405 · contract-architect"]
    R406["R406 · planner-reviewer"]
    R407["R407 · runtime-reviewer"]
    R408["R408 · contract-architect"]
    R409["R409 · planner-reviewer"]
    R410["R410 · runtime-reviewer"]
    R411["R411 · contract-architect"]
    R412["R412 · contract-architect"]
    R413["R413 · planner-reviewer"]
    R414["R414 · runtime-reviewer"]
    R415["R415 · contract-architect"]
    R416["R416 · planner-reviewer"]
    R417["R417 · runtime-reviewer"]
    R418["R418 · contract-architect"]
    R419["R419 · contract-architect"]
    R420["R420 · planner-reviewer"]
    R421["R421 · runtime-reviewer"]
    R422["R422 · contract-architect"]
    R423["R423 · planner-reviewer"]
    R424["R424 · runtime-reviewer"]
    R425["R425 · contract-architect"]
    R426["R426 · contract-architect"]
    R427["R427 · planner-reviewer"]
    R428["R428 · runtime-reviewer"]
    R429["R429 · contract-architect"]
    R430["R430 · planner-reviewer"]
    R431["R431 · runtime-reviewer"]
    R432["R432 · contract-architect"]
    R433["R433 · contract-architect"]
    R434["R434 · planner-reviewer"]
    R435["R435 · runtime-reviewer"]
    R436["R436 · contract-architect"]
    R437["R437 · planner-reviewer"]
    R438["R438 · runtime-reviewer"]
    R439["R439 · contract-architect"]
    R440["R440 · contract-architect"]
    R441["R441 · planner-reviewer"]
    R442["R442 · runtime-reviewer"]
    R443["R443 · contract-architect"]
    R444["R444 · planner-reviewer"]
    R445["R445 · runtime-reviewer"]
    R446["R446 · contract-architect"]
    R447["R447 · contract-architect"]
    R448["R448 · planner-reviewer"]
    R449["R449 · runtime-reviewer"]
    R450["R450 · contract-architect"]
    R451["R451 · planner-reviewer"]
    R452["R452 · runtime-reviewer"]
    R453["R453 · contract-architect"]
    R454["R454 · contract-architect"]
    R455["R455 · planner-reviewer"]
    R456["R456 · runtime-reviewer"]
    R457["R457 · contract-architect"]
    R458["R458 · planner-reviewer"]
    R459["R459 · runtime-reviewer"]
    R460["R460 · contract-architect"]
    R461["R461 · audio-buffers"]
    R462["R462 · dsp-vm"]
    R463["R463 · sequencer"]
    R464["R464 · object-store"]
    R465["R465 · object-store"]
    R466["R466 · lua-runtime"]
    R467["R467 · audio-buffers"]
    R468["R468 · virtual-rig"]
    R470["R470 · contract-architect"]
    R471["R471 · contract-architect"]
    R472["R472 · planner-reviewer"]
    R473["R473 · runtime-reviewer"]
    R474["R474 · consumer-engineer"]
    R475["R475 · contract-architect"]
    R476["R476 · planner-reviewer"]
    R477["R477 · runtime-reviewer"]
    R478["R478 · consumer-engineer"]
    R479["R479 · contract-architect"]
    R480["R480 · contract-architect"]
    R481["R481 · planner-reviewer"]
    R482["R482 · runtime-reviewer"]
    R483["R483 · consumer-engineer"]
    R484["R484 · contract-architect"]
    R485["R485 · planner-reviewer"]
    R486["R486 · runtime-reviewer"]
    R487["R487 · consumer-engineer"]
    R488["R488 · contract-architect"]
    R489["R489 · consumer-engineer"]
    R490["R490 · consumer-engineer"]
    R491["R491 · consumer-engineer"]
    R492["R492 · consumer-engineer"]
    R493["R493 · consumer-engineer"]
    R494["R494 · consumer-engineer"]
    R495["R495 · consumer-engineer"]
    R496["R496 · consumer-engineer"]
    R497["R497 · consumer-engineer"]
    R498["R498 · consumer-engineer"]
    R499["R499 · consumer-engineer"]
    R500["R500 · consumer-engineer"]
    R501["R501 · consumer-engineer"]
    R502["R502 · consumer-engineer"]
    R503["R503 · consumer-engineer"]
    R504["R504 · consumer-engineer"]
    R505["R505 · cpp-architect"]
    R506["R506 · cpp-editor"]
    R507["R507 · cpp-docs"]
    R508["R508 · cpp-consumer"]
    R509["R509 · cpp-reviewer"]
    R510["R510 · cpp-editor"]
    R511["R511 · cpp-docs"]
    R512["R512 · cpp-reviewer"]
    R513["R513 · cpp-docs"]
    R514["R514 · cpp-consumer"]
    R515["R515 · cpp-editor"]
    R516["R516 · cpp-reviewer"]
    R518["R518 · cpp-docs"]
    R519["R519 · cpp-author"]
    R520["R520 · cpp-consumer"]
    R521["R521 · cpp-editor"]
    R522["R522 · cpp-docs"]
    R523["R523 · cpp-editor"]
    R524["R524 · cpp-reader"]
    R525["R525 · cpp-auditor"]
    R517["R517 · coordinator"]
    R526["R526 · cpp-reader"]
    R527["R527 · cpp-editor"]
    R528["R528 · cpp-docs"]
    R529["R529 · cpp-author"]
    R530["R530 · cpp-editor"]
    R531["R531 · cpp-reader"]
    R534["R534 · cpp-author"]
    R535["R535 · cpp-reader"]
    R532["R532 · cpp-auditor"]
    R533["R533 · coordinator"]
    R536["R536 · cpp-author"]
    R537["R537 · cpp-architect"]
    R538["R538 · cpp-consumer"]
    R539["R539 · cpp-auditor"]
    R540["R540 · cpp-editor"]
    R541["R541 · coordinator"]
    R542["R542 · cfg-designer"]
    R543["R543 · cfg-platform"]
    R544["R544 · cfg-storage"]
    R545["R545 · cfg-review"]
    R546["R546 · coordinator"]
    R547["R547 · cfg-platform"]
    R548["R548 · cfg-designer"]
    R549["R549 · cfg-storage"]
    R550["R550 · cfg-review"]
    R551["R551 · coordinator"]
    R552["R552 · cfg-platform"]
    R553["R553 · cfg-designer"]
    R554["R554 · cfg-review"]
    R555["R555 · cfg-storage"]
    R556["R556 · cfg-designer"]
    R557["R557 · cfg-review"]
    R558["R558 · coordinator"]
    R559["R559 · cfg-platform"]
    R560["R560 · cfg-storage"]
    R561["R561 · cfg-designer"]
    R562["R562 · cfg-review"]
    R563["R563 · coordinator"]
    R564["R564 · cfg-platform"]
    R565["R565 · cfg-storage"]
    R566["R566 · cfg-designer"]
    R567["R567 · coordinator"]
    R568["R568 · coordinator"]
    R569["R569 · coordinator"]
    R570["R570 · coordinator"]
    R571["R571 · coordinator"]
    R572["R572 · cfg-designer"]
    R573["R573 · cfg-platform"]
    R574["R574 · cfg-engine"]
    R575["R575 · cfg-storage"]
    R576["R576 · cfg-review"]
    R577["R577 · coordinator"]
    R578["R578 · cfg-designer"]
    R579["R579 · cfg-platform"]
    R580["R580 · cfg-engine"]
    R581["R581 · coordinator"]
    R582["R582 · cfg-review"]
    R583["R583 · coordinator"]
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
    R204 --> R205
    R204 --> R206
    R204 --> R207
    R204 --> R208
    R204 --> R209
    R204 --> R210
    R204 --> R211
    R204 --> R212
    R204 --> R213
    R207 --> R214
    R206 --> R214
    R207 --> R215
    R205 --> R216
    R210 --> R216
    R211 --> R216
    R204 --> R217
    R209 --> R217
    R204 --> R218
    R209 --> R218
    R207 --> R219
    R206 --> R219
    R210 --> R220
    R211 --> R221
    R209 --> R221
    R211 --> R222
    R207 --> R223
    R206 --> R223
    R207 --> R224
    R207 --> R225
    R209 --> R225
    R207 --> R226
    R208 --> R226
    R207 --> R227
    R208 --> R227
    R206 --> R228
    R207 --> R229
    R208 --> R229
    R208 --> R230
    R207 --> R230
    R207 --> R231
    R208 --> R231
    R207 --> R232
    R206 --> R232
    R210 --> R233
    R209 --> R233
    R207 --> R233
    R213 --> R234
    R210 --> R235
    R211 --> R235
    R207 --> R236
    R234 --> R236
    R207 --> R237
    R206 --> R237
    R219 --> R237
    R215 --> R238
    R210 --> R239
    R224 --> R239
    R204 --> R240
    R215 --> R240
    R204 --> R241
    R230 --> R241
    R207 --> R242
    R206 --> R242
    R228 --> R242
    R207 --> R243
    R228 --> R243
    R207 --> R244
    R228 --> R244
    R208 --> R245
    R229 --> R245
    R208 --> R246
    R229 --> R246
    R230 --> R247
    R207 --> R247
    R208 --> R247
    R229 --> R248
    R230 --> R248
    R229 --> R249
    R207 --> R249
    R207 --> R250
    R208 --> R250
    R230 --> R250
    R208 --> R251
    R227 --> R251
    R234 --> R252
    R212 --> R253
    R234 --> R253
    R236 --> R254
    R217 --> R254
    R205 --> R254
    R236 --> R255
    R214 --> R255
    R209 --> R256
    R240 --> R256
    R209 --> R257
    R240 --> R257
    R240 --> R258
    R209 --> R258
    R210 --> R259
    R211 --> R259
    R240 --> R259
    R224 --> R260
    R240 --> R260
    R210 --> R260
    R209 --> R261
    R215 --> R261
    R240 --> R261
    R243 --> R262
    R215 --> R262
    R204 --> R263
    R241 --> R263
    R238 --> R264
    R208 --> R265
    R250 --> R265
    R252 --> R266
    R208 --> R266
    R234 --> R267
    R252 --> R267
    R207 --> R267
    R240 --> R268
    R209 --> R268
    R215 --> R269
    R238 --> R269
    R253 --> R270
    R252 --> R270
    R214 --> R270
    R252 --> R271
    R263 --> R272
    R240 --> R272
    R264 --> R273
    R240 --> R273
    R270 --> R274
    R236 --> R274
    R212 --> R274
    R271 --> R275
    R207 --> R275
    R209 --> R276
    R271 --> R276
    R209 --> R277
    R219 --> R277
    R271 --> R277
    R219 --> R278
    R271 --> R278
    R269 --> R279
    R238 --> R279
    R237 --> R280
    R271 --> R280
    R254 --> R281
    R236 --> R281
    R205 --> R281
    R214 --> R282
    R236 --> R282
    R255 --> R282
    R274 --> R282
    R229 --> R282
    R223 --> R282
    R220 --> R282
    R269 --> R282
    R209 --> R282
    R219 --> R282
    R210 --> R282
    R211 --> R282
    R238 --> R282
    R282 --> R283
    R237 --> R283
    R254 --> R283
    R225 --> R283
    R226 --> R283
    R282 --> R284
    R271 --> R284
    R275 --> R284
    R276 --> R284
    R285 --> R286
    R285 --> R287
    R286 --> R288
    R287 --> R288
    R288 --> R289
    R288 --> R290
    R289 --> R291
    R290 --> R291
    R291 --> R292
    R292 --> R293
    R292 --> R294
    R293 --> R295
    R294 --> R295
    R295 --> R296
    R295 --> R297
    R296 --> R298
    R297 --> R298
    R298 --> R299
    R291 --> R299
    R299 --> R300
    R299 --> R301
    R300 --> R302
    R301 --> R302
    R302 --> R303
    R302 --> R304
    R303 --> R305
    R304 --> R305
    R305 --> R306
    R291 --> R306
    R306 --> R307
    R306 --> R308
    R307 --> R309
    R308 --> R309
    R309 --> R310
    R309 --> R311
    R310 --> R312
    R311 --> R312
    R312 --> R313
    R291 --> R313
    R313 --> R314
    R313 --> R315
    R314 --> R316
    R315 --> R316
    R316 --> R317
    R316 --> R318
    R317 --> R319
    R318 --> R319
    R319 --> R320
    R305 --> R320
    R312 --> R320
    R320 --> R321
    R320 --> R322
    R321 --> R323
    R322 --> R323
    R323 --> R324
    R323 --> R325
    R324 --> R326
    R325 --> R326
    R326 --> R327
    R319 --> R327
    R327 --> R328
    R327 --> R329
    R328 --> R330
    R329 --> R330
    R330 --> R331
    R330 --> R332
    R331 --> R333
    R332 --> R333
    R333 --> R334
    R298 --> R334
    R312 --> R334
    R326 --> R334
    R334 --> R335
    R334 --> R336
    R335 --> R337
    R336 --> R337
    R337 --> R338
    R337 --> R339
    R338 --> R340
    R339 --> R340
    R340 --> R341
    R312 --> R341
    R319 --> R341
    R326 --> R341
    R341 --> R342
    R341 --> R343
    R342 --> R344
    R343 --> R344
    R344 --> R345
    R344 --> R346
    R345 --> R347
    R346 --> R347
    R347 --> R348
    R305 --> R348
    R312 --> R348
    R326 --> R348
    R348 --> R349
    R348 --> R350
    R349 --> R351
    R350 --> R351
    R351 --> R352
    R351 --> R353
    R352 --> R354
    R353 --> R354
    R354 --> R355
    R326 --> R355
    R333 --> R355
    R340 --> R355
    R355 --> R356
    R355 --> R357
    R356 --> R358
    R357 --> R358
    R358 --> R359
    R358 --> R360
    R359 --> R361
    R360 --> R361
    R361 --> R362
    R319 --> R362
    R326 --> R362
    R354 --> R362
    R362 --> R363
    R362 --> R364
    R363 --> R365
    R364 --> R365
    R365 --> R366
    R365 --> R367
    R366 --> R368
    R367 --> R368
    R368 --> R369
    R291 --> R369
    R326 --> R369
    R368 --> R370
    R298 --> R370
    R305 --> R370
    R354 --> R370
    R368 --> R371
    R291 --> R371
    R298 --> R371
    R305 --> R371
    R369 --> R371
    R370 --> R371
    R368 --> R372
    R291 --> R372
    R312 --> R372
    R319 --> R372
    R333 --> R372
    R369 --> R372
    R368 --> R373
    R319 --> R373
    R333 --> R373
    R372 --> R373
    R368 --> R374
    R312 --> R374
    R326 --> R374
    R340 --> R374
    R347 --> R374
    R368 --> R375
    R291 --> R375
    R319 --> R375
    R326 --> R375
    R333 --> R375
    R361 --> R375
    R369 --> R375
    R372 --> R375
    R368 --> R376
    R291 --> R376
    R298 --> R376
    R305 --> R376
    R312 --> R376
    R319 --> R376
    R326 --> R376
    R333 --> R376
    R340 --> R376
    R354 --> R376
    R361 --> R376
    R369 --> R376
    R370 --> R376
    R371 --> R376
    R372 --> R376
    R377 --> R378
    R377 --> R379
    R378 --> R380
    R379 --> R380
    R380 --> R381
    R380 --> R382
    R381 --> R383
    R382 --> R383
    R383 --> R469
    R383 --> R384
    R469 --> R384
    R384 --> R385
    R384 --> R386
    R385 --> R387
    R386 --> R387
    R387 --> R388
    R387 --> R389
    R388 --> R390
    R389 --> R390
    R390 --> R391
    R383 --> R391
    R391 --> R392
    R391 --> R393
    R392 --> R394
    R393 --> R394
    R394 --> R395
    R394 --> R396
    R395 --> R397
    R396 --> R397
    R397 --> R398
    R383 --> R398
    R398 --> R399
    R398 --> R400
    R399 --> R401
    R400 --> R401
    R401 --> R402
    R401 --> R403
    R402 --> R404
    R403 --> R404
    R488 --> R405
    R383 --> R405
    R405 --> R406
    R405 --> R407
    R406 --> R408
    R407 --> R408
    R489 --> R408
    R408 --> R409
    R408 --> R410
    R409 --> R411
    R410 --> R411
    R490 --> R411
    R411 --> R412
    R479 --> R412
    R488 --> R412
    R412 --> R413
    R412 --> R414
    R413 --> R415
    R414 --> R415
    R491 --> R415
    R415 --> R416
    R415 --> R417
    R416 --> R418
    R417 --> R418
    R492 --> R418
    R418 --> R419
    R411 --> R419
    R419 --> R420
    R419 --> R421
    R420 --> R422
    R421 --> R422
    R493 --> R422
    R422 --> R423
    R422 --> R424
    R423 --> R425
    R424 --> R425
    R494 --> R425
    R425 --> R426
    R390 --> R426
    R488 --> R426
    R418 --> R426
    R426 --> R427
    R426 --> R428
    R427 --> R429
    R428 --> R429
    R495 --> R429
    R429 --> R430
    R429 --> R431
    R430 --> R432
    R431 --> R432
    R496 --> R432
    R432 --> R433
    R488 --> R433
    R411 --> R433
    R418 --> R433
    R433 --> R434
    R433 --> R435
    R434 --> R436
    R435 --> R436
    R497 --> R436
    R436 --> R437
    R436 --> R438
    R437 --> R439
    R438 --> R439
    R498 --> R439
    R439 --> R440
    R479 --> R440
    R488 --> R440
    R418 --> R440
    R440 --> R441
    R440 --> R442
    R441 --> R443
    R442 --> R443
    R499 --> R443
    R443 --> R444
    R443 --> R445
    R444 --> R446
    R445 --> R446
    R500 --> R446
    R446 --> R447
    R418 --> R447
    R425 --> R447
    R432 --> R447
    R447 --> R448
    R447 --> R449
    R448 --> R450
    R449 --> R450
    R501 --> R450
    R450 --> R451
    R450 --> R452
    R451 --> R453
    R452 --> R453
    R502 --> R453
    R453 --> R454
    R411 --> R454
    R418 --> R454
    R446 --> R454
    R454 --> R455
    R454 --> R456
    R455 --> R457
    R456 --> R457
    R503 --> R457
    R457 --> R458
    R457 --> R459
    R458 --> R460
    R459 --> R460
    R504 --> R460
    R460 --> R461
    R383 --> R461
    R418 --> R461
    R460 --> R462
    R390 --> R462
    R479 --> R462
    R446 --> R462
    R460 --> R463
    R383 --> R463
    R390 --> R463
    R479 --> R463
    R461 --> R463
    R462 --> R463
    R460 --> R464
    R383 --> R464
    R488 --> R464
    R411 --> R464
    R425 --> R464
    R461 --> R464
    R460 --> R465
    R411 --> R465
    R425 --> R465
    R464 --> R465
    R460 --> R466
    R488 --> R466
    R418 --> R466
    R432 --> R466
    R439 --> R466
    R460 --> R467
    R383 --> R467
    R411 --> R467
    R418 --> R467
    R425 --> R467
    R453 --> R467
    R461 --> R467
    R464 --> R467
    R460 --> R468
    R383 --> R468
    R390 --> R468
    R479 --> R468
    R488 --> R468
    R411 --> R468
    R418 --> R468
    R425 --> R468
    R432 --> R468
    R446 --> R468
    R453 --> R468
    R461 --> R468
    R462 --> R468
    R463 --> R468
    R464 --> R468
    R383 --> R470
    R390 --> R470
    R397 --> R470
    R404 --> R470
    R390 --> R471
    R383 --> R471
    R470 --> R471
    R397 --> R471
    R471 --> R472
    R471 --> R473
    R471 --> R474
    R472 --> R475
    R473 --> R475
    R474 --> R475
    R475 --> R476
    R475 --> R477
    R475 --> R478
    R476 --> R479
    R477 --> R479
    R478 --> R479
    R479 --> R480
    R383 --> R480
    R470 --> R480
    R404 --> R480
    R480 --> R481
    R480 --> R482
    R480 --> R483
    R481 --> R484
    R482 --> R484
    R483 --> R484
    R484 --> R485
    R484 --> R486
    R484 --> R487
    R485 --> R488
    R486 --> R488
    R487 --> R488
    R405 --> R489
    R408 --> R490
    R412 --> R491
    R415 --> R492
    R419 --> R493
    R422 --> R494
    R426 --> R495
    R429 --> R496
    R433 --> R497
    R436 --> R498
    R440 --> R499
    R443 --> R500
    R447 --> R501
    R450 --> R502
    R454 --> R503
    R457 --> R504
    R505 --> R507
    R505 --> R508
    R505 --> R510
    R506 --> R510
    R507 --> R511
    R510 --> R511
    R509 --> R511
    R505 --> R512
    R508 --> R512
    R511 --> R513
    R508 --> R514
    R513 --> R515
    R514 --> R515
    R512 --> R515
    R515 --> R516
    R518 --> R522
    R519 --> R522
    R520 --> R522
    R521 --> R522
    R522 --> R523
    R523 --> R524
    R523 --> R525
    R524 --> R525
    R525 --> R517
    R526 --> R529
    R527 --> R529
    R528 --> R529
    R529 --> R530
    R530 --> R531
    R531 --> R534
    R534 --> R535
    R535 --> R532
    R532 --> R533
    R536 --> R540
    R537 --> R540
    R538 --> R540
    R539 --> R540
    R540 --> R541
    R542 --> R545
    R543 --> R545
    R544 --> R545
    R545 --> R546
    R546 --> R547
    R547 --> R548
    R547 --> R549
    R547 --> R550
    R548 --> R551
    R549 --> R551
    R550 --> R551
    R551 --> R552
    R551 --> R553
    R552 --> R554
    R553 --> R554
    R554 --> R555
    R554 --> R556
    R555 --> R557
    R556 --> R557
    R557 --> R558
    R558 --> R559
    R558 --> R560
    R558 --> R561
    R559 --> R562
    R560 --> R562
    R561 --> R562
    R562 --> R563
    R563 --> R564
    R563 --> R565
    R563 --> R566
    R564 --> R567
    R565 --> R567
    R566 --> R567
    R567 --> R568
    R568 --> R569
    R569 --> R570
    R570 --> R571
    R571 --> R572
    R571 --> R573
    R571 --> R574
    R571 --> R575
    R572 --> R576
    R573 --> R576
    R574 --> R576
    R575 --> R576
    R576 --> R577
    R577 --> R578
    R577 --> R579
    R577 --> R580
    R577 --> R581
    R578 --> R582
    R579 --> R582
    R580 --> R582
    R581 --> R582
    R582 --> R583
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
| R186 Recover the Linux Zero image and boot straight into headless play | R180 | — | — | — |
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
| R200 Correct Circuit Studio sample retriggers | R199 | — | — | — |
| R201 Clarify Circuit showcase imports | R199 | — | — | — |
| R202 Open original Circuit ZIPs in Recorder | R199 | — | — | — |
| R203 Open original Circuit ZIPs in Circuit Duet | R199 | — | — | — |
| R204 FW-T05 — Freeze the minimal experiment contract and deterministic test runner | — | — | R205 R206 R207 R208 R209 R210 R211 R212 R213 R217 R218 R240 R241 R263 | — |
| R205 FW-E01 — Start a minimal bootstrap without a musical engine | R204 | R212 | R216 R254 R281 | R217 R236 R255 |
| R206 FW-E02-CLOCK — Prove the absolute audio-frame/block clock | R204 | — | R214 R219 R223 R228 R232 R237 R242 | R215 |
| R207 FW-E02-MEM — Prove arena, circular windows and publication semantics | R204 | — | R214 R215 R219 R223 R224 R225 R226 R227 R229 R230 R231 R232 R233 R236 R237 R242 R243 R244 R247 R249 R250 R267 R275 | R234 R238 R253 |
| R208 FW-E08 — Qualify shared numerical primitives | R204 | — | R226 R227 R229 R230 R231 R245 R246 R247 R250 R251 R265 R266 | R213 R224 R252 R271 |
| R209 FW-HAL-COMM — Validate one bidirectional communication-stream contract | R204 | — | R217 R218 R221 R225 R233 R256 R257 R258 R261 R268 R276 R277 R282 | R228 R274 |
| R210 FW-HAL-CONTROL — Normalize physical/virtual control inputs | R204 | — | R216 R220 R233 R235 R239 R259 R260 R282 | — |
| R211 FW-HAL-PIXEL — Unify pixel surfaces without musical feedback logic | R204 | — | R216 R221 R222 R235 R259 R282 | R220 R231 |
| R212 FW-T01 — Compile a small declarative board and performance description | R204 | — | R253 R274 | R205 R234 |
| R213 FW-T02 — Generate and package one actual native module | R204 | R208 | R234 | R229 |
| R214 FW-E02 — Prove the cooperative per-core scheduler | R207 R206 | R215 R218 | R255 R270 R282 | R218 R223 R236 R269 R275 |
| R215 FW-E02-ASYNC — Prove bounded request/completion and ownership | R207 | R206 | R238 R240 R261 R262 R269 | R214 |
| R216 FW-E03 — Prove BIOS boot-only interaction and handoff | R205 R210 R211 | R218 R255 | — | R222 R235 R255 |
| R217 FW-E04 — Discover stable endpoints and stack identities | R204 R209 | R205 R218 | R254 | R223 R237 R253 R256 R268 |
| R218 FW-E07 — Prove nonblocking diagnostics and console transport | R204 R209 | R214 | — | R214 R216 R217 R222 R231 R237 R261 R264 R268 R271 R275 R276 R282 |
| R219 FW-HAL-AUDIO — Validate the 32-frame audio endpoint contract | R207 R206 | — | R237 R277 R278 R282 | R226 R230 R274 R276 |
| R220 FW-I03 — Build one reusable local-panel gesture module | R210 | R223 R224 R240 R211 | R282 | R222 R235 R259 |
| R221 FW-I04 — Project musical state to light surfaces | R211 R209 | R256 R257 R226 R240 | — | R256 R257 |
| R222 FW-I08 — Render bounded OLED/text status | R211 | R218 R240 R220 R216 | — | R235 R272 |
| R223 FW-L01 — Publish a live Patchbay binding revision | R207 R206 | R214 R217 R225 R226 | R282 | R220 R225 R226 R240 R256 R261 R265 |
| R224 FW-L02 — Publish a bounded shared parameter bank | R207 | R208 R227 | R239 R260 | R220 R225 R226 R227 R229 R240 R242 R250 R251 R256 R261 R265 R282 |
| R225 FW-P01 — Transform MIDI windows without owning the Patchbay | R207 R209 | R223 R224 | R283 | R223 R227 R233 R242 R257 R266 R267 |
| R226 FW-P03 — Mix audio blocks as an ordinary processing module | R207 R208 | R223 R224 R219 | R283 | R221 R223 R231 R232 R249 R251 R265 |
| R227 FW-P04 — Process modulation using the same buffer ABI | R207 R208 | R224 R228 R225 | R251 | R224 R239 R245 R246 R250 R260 R267 |
| R228 FW-P05 — Map musical transport onto the absolute block clock | R206 | R209 R237 R240 | R242 R243 R244 | R227 R232 R233 |
| R229 FW-P08 — Build the independent reference synth | R207 R208 | R213 R252 R224 | R245 R246 R248 R249 R282 | R274 |
| R230 FW-P17 — Prove PCM conversion and resampling primitives | R208 R207 | R219 | R241 R247 R248 R250 | — |
| R231 FW-P18 — Separate PB metering from bounded analysis work | R207 R208 | R218 R226 R211 | — | — |
| R232 FW-P21 — Capture and replay a bounded SRAM tape loop | R207 R206 | R269 R226 R273 R228 | — | R273 |
| R233 FW-P22 — Map MIDI to normalized CV/gate and back | R210 R209 R207 | R225 R228 | — | — |
| R234 FW-T02-LINK — Link immutable and mutable-binding native images offline | R213 | R207 R212 | R236 R252 R253 R267 | — |
| R235 FW-Q06 — Qualify one physical panel adapter without a musical UI | R210 R211 | R220 R259 R222 R216 | — | — |
| R236 FW-E02-LOAD — Load and initialize a prepared image | R207 R234 | R205 R214 | R254 R255 R274 R281 R282 | R267 |
| R237 FW-E06 — Replicate shared windows over a virtual TDM link | R207 R206 R219 | R217 R218 | R280 R283 | R228 R254 R278 |
| R238 FW-HAL-STORAGE — Validate an asynchronous storage and transfer HAL | R215 | R207 | R264 R269 R279 R282 | — |
| R239 FW-I05 — Map normalized HID to musical controls | R210 R224 | R227 R260 | — | — |
| R240 FW-L03 — Prove applied-state and action dispatch independent of UI | R204 R215 | R223 R224 | R256 R257 R258 R259 R260 R261 R268 R272 R273 | R220 R221 R222 R228 |
| R241 FW-L07 — Prepare media using bounded/offline parsers | R204 R230 | R264 R262 | R263 | R247 R262 R272 |
| R242 FW-P02 — Generate timed MIDI independently of a song | R207 R206 R228 | R225 R224 | — | R257 |
| R243 FW-P06 — Play prepared score/automation windows only | R207 R228 | R262 R269 R248 | R262 | R248 R256 R257 R259 R283 |
| R244 FW-P07 — Capture retrospective MIDI history independently | R207 R228 | R262 R273 | — | R262 |
| R245 FW-P09 — Build the native FM voice as an independent provider | R208 R229 | R252 R227 R263 | — | R249 |
| R246 FW-P10 — Build bounded additive/formant synthesis | R208 R229 | R227 R263 | — | — |
| R247 FW-P11 — Play prepared SRAM samples without storage | R230 R207 R208 | R269 R263 R241 R249 | — | R248 R249 R263 R272 |
| R248 FW-P12 — Build one bounded drum/kit processor | R229 R230 | R247 R263 R243 | — | R243 R249 R257 |
| R249 FW-P13 — Share voices and layers through an explicit provider interface | R229 R207 | R245 R247 R248 R226 R263 | — | R247 |
| R250 FW-P14 — Prove bounded delay and modulated delay family | R207 R208 R230 | R227 R224 | R265 | — |
| R251 FW-P16 — Prove amplitude, nonlinear and dynamics processing | R208 R227 | R226 R224 | — | — |
| R252 FW-T02-AUDIT — Audit bounded generated machine-code paths in an emulator | R234 | R208 | R266 R267 R270 R271 | R229 R245 R261 |
| R253 FW-T03 — Allocate memory and physical resources offline | R212 R234 | R217 R207 | R270 | — |
| R254 FW-E05 — Prepare SWD deployment to three flashless workers without live hardware | R236 R217 R205 | R237 R255 | R281 R283 | — |
| R255 FW-E09 — Prove performance selection as an explicit lifecycle | R236 R214 | R205 R264 R263 R216 | R282 | R216 R254 R263 R273 |
| R256 FW-I01 — Drive the APC surface through typed actions | R209 R240 | R223 R224 R243 R221 R217 | — | R221 |
| R257 FW-I02 — Port P85 Wrap to the same action/buffer contracts | R209 R240 | R225 R242 R243 R248 R221 R263 | — | R221 |
| R258 FW-I06 — Expose one applied session to remote/local views | R240 R209 | R268 R263 R273 R274 | — | R272 |
| R259 FW-I07 — Use the LCD HAT as a portable interaction surface | R210 R211 R240 | R220 R243 R262 R263 | — | R235 |
| R260 FW-I09 — Learn and replay bounded control mappings/macros | R224 R240 R210 | R273 R261 R227 | — | R239 |
| R261 FW-I11 — Prove bounded Lua console slices and native bindings | R209 R215 R240 | R223 R224 R264 R218 R252 | — | R260 |
| R262 FW-L04 — Edit and prepare sequencer data without blocking playback | R243 R215 | R244 R264 R241 R269 | — | R241 R243 R244 R259 R273 |
| R263 FW-L05 — Select prepared assets and instruments by stable identity | R204 R241 | R264 R269 R247 R255 | R272 | R245 R246 R247 R248 R249 R255 R257 R258 R259 R273 |
| R264 FW-L06 — Prove portable VFS/object handles | R238 | R218 | R273 | R241 R255 R261 R262 R263 R269 R279 |
| R265 FW-P15 — Prove one bounded reverb return | R208 R250 | R226 R223 R224 | — | — |
| R266 FW-P19 — Qualify optional VM/MSP execution, not a mandatory interpreter | R252 R208 | R225 R267 | — | — |
| R267 FW-P20 — Compile a custom mixed-I/O native module | R234 R252 R207 | R236 R225 R227 | — | R266 |
| R268 FW-P23 — Coordinate a network session as a bounded service | R240 R209 | R217 R218 R273 | — | R258 |
| R269 FW-P24 — Prove autonomous prefetch and drain as a bounded service | R215 R238 | R264 R214 | R279 R282 | R232 R243 R247 R262 R263 R270 R273 |
| R270 FW-T03-TIME — Validate temporal admission offline | R253 R252 R214 | R271 R275 R269 | R274 | — |
| R271 FW-Q01 — Calibrate instruction-path cost in internal SRAM | R252 | R208 R218 | R275 R276 R277 R278 R280 R284 | R270 |
| R272 FW-I10 — Browse and audition prepared library assets | R263 R240 | R247 R241 R273 R222 R258 | — | — |
| R273 FW-L08 — Persist project state and take references transactionally | R264 R240 | R262 R263 R232 R269 R255 | — | R232 R244 R258 R260 R268 R272 |
| R274 FW-T04 — Demonstrate the browser Workbench with one editable prepared graph | R270 R236 R212 | R229 R209 R219 | R282 | R258 |
| R275 FW-Q02 — Measure SRAM-bank, other-core, IRQ and DMA interference | R271 R207 | R214 R218 | R284 | R270 R276 R277 R278 R279 R280 R281 |
| R276 FW-Q03 — Qualify USB device service deadlines on Core 0 | R209 R271 | R219 R275 R218 | R284 | R277 |
| R277 FW-Q04 — Qualify native/PIO USB host under competing traffic | R209 R219 R271 | R275 R276 | — | R284 |
| R278 FW-Q05 — Qualify one physical audio endpoint and its deadlines | R219 R271 | R275 R237 | — | R280 R284 |
| R279 FW-Q07 — Measure real storage latency and required SRAM ready windows | R269 R238 | R275 R264 | — | R284 |
| R280 FW-Q08 — Qualify physical TDM buffer exchange across two nodes | R237 R271 | R275 R278 | — | R281 R283 R284 |
| R281 FW-Q09 — Qualify SWD boot of a flashless worker | R254 R236 R205 | R280 R275 | — | R283 R284 |
| R282 FW-G01 — Validate one representative local performance slice, not the complete firmware | R214 R236 R255 R274 R229 R223 R220 R269 R209 R219 R210 R211 R238 | R224 R218 | R283 R284 | — |
| R283 FW-G02 — Validate the same contract across simulated independent nodes | R282 R237 R254 R225 R226 | R280 R281 R243 | — | — |
| R284 FW-G03 — Qualify one selected physical reference schedule with concurrent HAL work | R282 R271 R275 R276 | R277 R278 R279 R280 R281 | — | — |
| R285 CD-D01-draft — Draft and research: Shared Memory & Circular Buffers | — | — | R286 R287 | — |
| R286 CD-D01-planner-1 — Planner review 1: Shared Memory & Circular Buffers | R285 | — | R288 | — |
| R287 CD-D01-runtime-1 — Runtime review 1: Shared Memory & Circular Buffers | R285 | — | R288 | — |
| R288 CD-D01-refine — Refine after both first reviews: Shared Memory & Circular Buffers | R286 R287 | — | R289 R290 | — |
| R289 CD-D01-planner-2 — Planner review 2: Shared Memory & Circular Buffers | R288 | — | R291 | — |
| R290 CD-D01-runtime-2 — Runtime review 2: Shared Memory & Circular Buffers | R288 | — | R291 | — |
| R291 CD-D01-final — Finalize and publish: Shared Memory & Circular Buffers | R289 R290 | — | R292 R299 R306 R313 R369 R371 R372 R375 R376 | — |
| R292 CD-D02-draft — Draft and research: MIDI Events & Communication Streams | R291 | — | R293 R294 | — |
| R293 CD-D02-planner-1 — Planner review 1: MIDI Events & Communication Streams | R292 | — | R295 | — |
| R294 CD-D02-runtime-1 — Runtime review 1: MIDI Events & Communication Streams | R292 | — | R295 | — |
| R295 CD-D02-refine — Refine after both first reviews: MIDI Events & Communication Streams | R293 R294 | — | R296 R297 | — |
| R296 CD-D02-planner-2 — Planner review 2: MIDI Events & Communication Streams | R295 | — | R298 | — |
| R297 CD-D02-runtime-2 — Runtime review 2: MIDI Events & Communication Streams | R295 | — | R298 | — |
| R298 CD-D02-final — Finalize and publish: MIDI Events & Communication Streams | R296 R297 | — | R299 R334 R370 R371 R376 | — |
| R299 CD-D03-draft — Draft and research: Processing ABI, Instances & Voices | R298 R291 | — | R300 R301 | — |
| R300 CD-D03-planner-1 — Planner review 1: Processing ABI, Instances & Voices | R299 | — | R302 | — |
| R301 CD-D03-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices | R299 | — | R302 | — |
| R302 CD-D03-refine — Refine after both first reviews: Processing ABI, Instances & Voices | R300 R301 | — | R303 R304 | — |
| R303 CD-D03-planner-2 — Planner review 2: Processing ABI, Instances & Voices | R302 | — | R305 | — |
| R304 CD-D03-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices | R302 | — | R305 | — |
| R305 CD-D03-final — Finalize and publish: Processing ABI, Instances & Voices | R303 R304 | — | R306 R320 R348 R370 R371 R376 | — |
| R306 CD-D04-draft — Draft and research: Callable Libraries | R305 R291 | — | R307 R308 | — |
| R307 CD-D04-planner-1 — Planner review 1: Callable Libraries | R306 | — | R309 | — |
| R308 CD-D04-runtime-1 — Runtime review 1: Callable Libraries | R306 | — | R309 | — |
| R309 CD-D04-refine — Refine after both first reviews: Callable Libraries | R307 R308 | — | R310 R311 | — |
| R310 CD-D04-planner-2 — Planner review 2: Callable Libraries | R309 | — | R312 | — |
| R311 CD-D04-runtime-2 — Runtime review 2: Callable Libraries | R309 | — | R312 | — |
| R312 CD-D04-final — Finalize and publish: Callable Libraries | R310 R311 | — | R313 R320 R334 R341 R348 R372 R374 R376 | — |
| R313 CD-D05-draft — Draft and research: HAL, DMA & Asynchronous Operations | R312 R291 | — | R314 R315 | — |
| R314 CD-D05-planner-1 — Planner review 1: HAL, DMA & Asynchronous Operations | R313 | — | R316 | — |
| R315 CD-D05-runtime-1 — Runtime review 1: HAL, DMA & Asynchronous Operations | R313 | — | R316 | — |
| R316 CD-D05-refine — Refine after both first reviews: HAL, DMA & Asynchronous Operations | R314 R315 | — | R317 R318 | — |
| R317 CD-D05-planner-2 — Planner review 2: HAL, DMA & Asynchronous Operations | R316 | — | R319 | — |
| R318 CD-D05-runtime-2 — Runtime review 2: HAL, DMA & Asynchronous Operations | R316 | — | R319 | — |
| R319 CD-D05-final — Finalize and publish: HAL, DMA & Asynchronous Operations | R317 R318 | — | R320 R327 R341 R362 R372 R373 R375 R376 | — |
| R320 CD-D06-draft — Draft and research: Scheduler, Core Allocation & Timing | R319 R305 R312 | — | R321 R322 | — |
| R321 CD-D06-planner-1 — Planner review 1: Scheduler, Core Allocation & Timing | R320 | — | R323 | — |
| R322 CD-D06-runtime-1 — Runtime review 1: Scheduler, Core Allocation & Timing | R320 | — | R323 | — |
| R323 CD-D06-refine — Refine after both first reviews: Scheduler, Core Allocation & Timing | R321 R322 | — | R324 R325 | — |
| R324 CD-D06-planner-2 — Planner review 2: Scheduler, Core Allocation & Timing | R323 | — | R326 | — |
| R325 CD-D06-runtime-2 — Runtime review 2: Scheduler, Core Allocation & Timing | R323 | — | R326 | — |
| R326 CD-D06-final — Finalize and publish: Scheduler, Core Allocation & Timing | R324 R325 | — | R327 R334 R341 R348 R355 R362 R369 R374 R375 R376 | — |
| R327 CD-D07-draft — Draft and research: Streaming & Storage | R326 R319 | — | R328 R329 | — |
| R328 CD-D07-planner-1 — Planner review 1: Streaming & Storage | R327 | — | R330 | — |
| R329 CD-D07-runtime-1 — Runtime review 1: Streaming & Storage | R327 | — | R330 | — |
| R330 CD-D07-refine — Refine after both first reviews: Streaming & Storage | R328 R329 | — | R331 R332 | — |
| R331 CD-D07-planner-2 — Planner review 2: Streaming & Storage | R330 | — | R333 | — |
| R332 CD-D07-runtime-2 — Runtime review 2: Streaming & Storage | R330 | — | R333 | — |
| R333 CD-D07-final — Finalize and publish: Streaming & Storage | R331 R332 | — | R334 R355 R372 R373 R375 R376 | — |
| R334 CD-D08-draft — Draft and research: Interaction & Shared State | R333 R298 R312 R326 | — | R335 R336 | — |
| R335 CD-D08-planner-1 — Planner review 1: Interaction & Shared State | R334 | — | R337 | — |
| R336 CD-D08-runtime-1 — Runtime review 1: Interaction & Shared State | R334 | — | R337 | — |
| R337 CD-D08-refine — Refine after both first reviews: Interaction & Shared State | R335 R336 | — | R338 R339 | — |
| R338 CD-D08-planner-2 — Planner review 2: Interaction & Shared State | R337 | — | R340 | — |
| R339 CD-D08-runtime-2 — Runtime review 2: Interaction & Shared State | R337 | — | R340 | — |
| R340 CD-D08-final — Finalize and publish: Interaction & Shared State | R338 R339 | — | R341 R355 R374 R376 | — |
| R341 CD-D09-draft — Draft and research: Preemptible Lua Runtime | R340 R312 R319 R326 | — | R342 R343 | — |
| R342 CD-D09-planner-1 — Planner review 1: Preemptible Lua Runtime | R341 | — | R344 | — |
| R343 CD-D09-runtime-1 — Runtime review 1: Preemptible Lua Runtime | R341 | — | R344 | — |
| R344 CD-D09-refine — Refine after both first reviews: Preemptible Lua Runtime | R342 R343 | — | R345 R346 | — |
| R345 CD-D09-planner-2 — Planner review 2: Preemptible Lua Runtime | R344 | — | R347 | — |
| R346 CD-D09-runtime-2 — Runtime review 2: Preemptible Lua Runtime | R344 | — | R347 | — |
| R347 CD-D09-final — Finalize and publish: Preemptible Lua Runtime | R345 R346 | — | R348 R374 | — |
| R348 CD-D10-draft — Draft and research: Native Linking & Module Packaging | R347 R305 R312 R326 | — | R349 R350 | — |
| R349 CD-D10-planner-1 — Planner review 1: Native Linking & Module Packaging | R348 | — | R351 | — |
| R350 CD-D10-runtime-1 — Runtime review 1: Native Linking & Module Packaging | R348 | — | R351 | — |
| R351 CD-D10-refine — Refine after both first reviews: Native Linking & Module Packaging | R349 R350 | — | R352 R353 | — |
| R352 CD-D10-planner-2 — Planner review 2: Native Linking & Module Packaging | R351 | — | R354 | — |
| R353 CD-D10-runtime-2 — Runtime review 2: Native Linking & Module Packaging | R351 | — | R354 | — |
| R354 CD-D10-final — Finalize and publish: Native Linking & Module Packaging | R352 R353 | — | R355 R362 R370 R376 | — |
| R355 CD-D11-draft — Draft and research: Browser Configuration & Validation | R354 R326 R333 R340 | — | R356 R357 | — |
| R356 CD-D11-planner-1 — Planner review 1: Browser Configuration & Validation | R355 | — | R358 | — |
| R357 CD-D11-runtime-1 — Runtime review 1: Browser Configuration & Validation | R355 | — | R358 | — |
| R358 CD-D11-refine — Refine after both first reviews: Browser Configuration & Validation | R356 R357 | — | R359 R360 | — |
| R359 CD-D11-planner-2 — Planner review 2: Browser Configuration & Validation | R358 | — | R361 | — |
| R360 CD-D11-runtime-2 — Runtime review 2: Browser Configuration & Validation | R358 | — | R361 | — |
| R361 CD-D11-final — Finalize and publish: Browser Configuration & Validation | R359 R360 | — | R362 R375 R376 | — |
| R362 CD-D12-draft — Draft and research: Distributed Processing & Deployment | R361 R319 R326 R354 | — | R363 R364 | — |
| R363 CD-D12-planner-1 — Planner review 1: Distributed Processing & Deployment | R362 | — | R365 | — |
| R364 CD-D12-runtime-1 — Runtime review 1: Distributed Processing & Deployment | R362 | — | R365 | — |
| R365 CD-D12-refine — Refine after both first reviews: Distributed Processing & Deployment | R363 R364 | — | R366 R367 | — |
| R366 CD-D12-planner-2 — Planner review 2: Distributed Processing & Deployment | R365 | — | R368 | — |
| R367 CD-D12-runtime-2 — Runtime review 2: Distributed Processing & Deployment | R365 | — | R368 | — |
| R368 CD-D12-final — Finalize and publish: Distributed Processing & Deployment | R366 R367 | — | R369 R370 R371 R372 R373 R374 R375 R376 | — |
| R369 CD-V01 — Direct shared windows without mandatory leases | R368 R291 R326 | — | R371 R372 R375 R376 | — |
| R370 CD-V02 — One native voice kernel, multiple contexts | R368 R298 R305 R354 | — | R371 R376 | — |
| R371 CD-V03 — One MIDI window across the processing chain | R368 R291 R298 R305 R369 R370 | — | R376 | — |
| R372 CD-V04 — Whole-range asynchronous DMA streaming | R368 R291 R312 R319 R333 R369 | — | R373 R375 R376 | — |
| R373 CD-V05 — SD SPI versus native SD 4-bit | R368 R319 R333 R372 | — | — | R376 |
| R374 CD-V06 — Suspend and resume Lua only | R368 R312 R326 R340 R347 | — | — | R376 |
| R375 CD-V07 — Two-core scheduling and SRAM/DMA placement | R368 R291 R319 R326 R333 R361 R369 R372 | — | — | R376 |
| R376 CD-V08 — Minimal composition using finalized contracts | R368 R291 R298 R305 R312 R319 R326 R333 R340 R354 R361 R369 R370 R371 R372 | R373 R374 R375 | — | — |
| R377 API-D01-draft — Draft and research: Shared Memory & Circular Buffers | — | — | R378 R379 | — |
| R378 API-D01-planner-1 — Planner review 1: Shared Memory & Circular Buffers | R377 | — | R380 | — |
| R379 API-D01-runtime-1 — Runtime review 1: Shared Memory & Circular Buffers | R377 | — | R380 | — |
| R380 API-D01-refine — Refine after both first reviews: Shared Memory & Circular Buffers | R378 R379 | — | R381 R382 | — |
| R381 API-D01-planner-2 — Planner review 2: Shared Memory & Circular Buffers | R380 | — | R383 | — |
| R382 API-D01-runtime-2 — Runtime review 2: Shared Memory & Circular Buffers | R380 | — | R383 | — |
| R383 API-D01-final — Finalize and publish: Shared Memory & Circular Buffers | R381 R382 | — | R469 R384 R391 R398 R405 R461 R463 R464 R467 R468 R470 R471 R480 | — |
| R469 API-D01-listen — Playable publication for Shared Memory & Circular Buffers | R383 | — | R384 | — |
| R384 API-D02-draft — Draft and research: MIDI Events & Communication Streams | R383 R469 | — | R385 R386 | — |
| R385 API-D02-planner-1 — Planner review 1: MIDI Events & Communication Streams | R384 | — | R387 | — |
| R386 API-D02-runtime-1 — Runtime review 1: MIDI Events & Communication Streams | R384 | — | R387 | — |
| R387 API-D02-refine — Refine after both first reviews: MIDI Events & Communication Streams | R385 R386 | — | R388 R389 | — |
| R388 API-D02-planner-2 — Planner review 2: MIDI Events & Communication Streams | R387 | — | R390 | — |
| R389 API-D02-runtime-2 — Runtime review 2: MIDI Events & Communication Streams | R387 | — | R390 | — |
| R390 API-D02-final — Finalize and publish: MIDI Events & Communication Streams | R388 R389 | — | R391 R426 R462 R463 R468 R470 R471 | — |
| R391 API-D03-draft — Draft and research: Processing ABI, Instances & Voices | R390 R383 | — | R392 R393 | — |
| R392 API-D03-planner-1 — Planner review 1: Processing ABI, Instances & Voices | R391 | — | R394 | — |
| R393 API-D03-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices | R391 | — | R394 | — |
| R394 API-D03-refine — Refine after both first reviews: Processing ABI, Instances & Voices | R392 R393 | — | R395 R396 | — |
| R395 API-D03-planner-2 — Planner review 2: Processing ABI, Instances & Voices | R394 | — | R397 | — |
| R396 API-D03-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices | R394 | — | R397 | — |
| R397 API-D03-final — Finalize and publish: Processing ABI, Instances & Voices | R395 R396 | — | R398 R470 R471 | — |
| R398 API-D04-draft — Draft and research: Callable Libraries | R397 R383 | — | R399 R400 | — |
| R399 API-D04-planner-1 — Planner review 1: Callable Libraries | R398 | — | R401 | — |
| R400 API-D04-runtime-1 — Runtime review 1: Callable Libraries | R398 | — | R401 | — |
| R401 API-D04-refine — Refine after both first reviews: Callable Libraries | R399 R400 | — | R402 R403 | — |
| R402 API-D04-planner-2 — Planner review 2: Callable Libraries | R401 | — | R404 | — |
| R403 API-D04-runtime-2 — Runtime review 2: Callable Libraries | R401 | — | R404 | — |
| R404 API-D04-final — Finalize and publish: Callable Libraries | R402 R403 | — | R470 R480 | — |
| R405 API-D05-draft — Draft and research: HAL, DMA & Asynchronous Operations | R488 R383 | — | R406 R407 R489 | — |
| R406 API-D05-planner-1 — Planner review 1: HAL, DMA & Asynchronous Operations | R405 | — | R408 | — |
| R407 API-D05-runtime-1 — Runtime review 1: HAL, DMA & Asynchronous Operations | R405 | — | R408 | — |
| R408 API-D05-refine — Refine after both first reviews: HAL, DMA & Asynchronous Operations | R406 R407 R489 | — | R409 R410 R490 | — |
| R409 API-D05-planner-2 — Planner review 2: HAL, DMA & Asynchronous Operations | R408 | — | R411 | — |
| R410 API-D05-runtime-2 — Runtime review 2: HAL, DMA & Asynchronous Operations | R408 | — | R411 | — |
| R411 API-D05-final — Finalize and publish: HAL, DMA & Asynchronous Operations | R409 R410 R490 | — | R412 R419 R433 R454 R464 R465 R467 R468 | — |
| R412 API-D06-draft — Draft and research: Scheduler, Core Allocation & Timing | R411 R479 R488 | — | R413 R414 R491 | — |
| R413 API-D06-planner-1 — Planner review 1: Scheduler, Core Allocation & Timing | R412 | — | R415 | — |
| R414 API-D06-runtime-1 — Runtime review 1: Scheduler, Core Allocation & Timing | R412 | — | R415 | — |
| R415 API-D06-refine — Refine after both first reviews: Scheduler, Core Allocation & Timing | R413 R414 R491 | — | R416 R417 R492 | — |
| R416 API-D06-planner-2 — Planner review 2: Scheduler, Core Allocation & Timing | R415 | — | R418 | — |
| R417 API-D06-runtime-2 — Runtime review 2: Scheduler, Core Allocation & Timing | R415 | — | R418 | — |
| R418 API-D06-final — Finalize and publish: Scheduler, Core Allocation & Timing | R416 R417 R492 | — | R419 R426 R433 R440 R447 R454 R461 R466 R467 R468 | — |
| R419 API-D07-draft — Draft and research: Streaming & Storage | R418 R411 | — | R420 R421 R493 | — |
| R420 API-D07-planner-1 — Planner review 1: Streaming & Storage | R419 | — | R422 | — |
| R421 API-D07-runtime-1 — Runtime review 1: Streaming & Storage | R419 | — | R422 | — |
| R422 API-D07-refine — Refine after both first reviews: Streaming & Storage | R420 R421 R493 | — | R423 R424 R494 | — |
| R423 API-D07-planner-2 — Planner review 2: Streaming & Storage | R422 | — | R425 | — |
| R424 API-D07-runtime-2 — Runtime review 2: Streaming & Storage | R422 | — | R425 | — |
| R425 API-D07-final — Finalize and publish: Streaming & Storage | R423 R424 R494 | — | R426 R447 R464 R465 R467 R468 | — |
| R426 API-D08-draft — Draft and research: Interaction & Shared State | R425 R390 R488 R418 | — | R427 R428 R495 | — |
| R427 API-D08-planner-1 — Planner review 1: Interaction & Shared State | R426 | — | R429 | — |
| R428 API-D08-runtime-1 — Runtime review 1: Interaction & Shared State | R426 | — | R429 | — |
| R429 API-D08-refine — Refine after both first reviews: Interaction & Shared State | R427 R428 R495 | — | R430 R431 R496 | — |
| R430 API-D08-planner-2 — Planner review 2: Interaction & Shared State | R429 | — | R432 | — |
| R431 API-D08-runtime-2 — Runtime review 2: Interaction & Shared State | R429 | — | R432 | — |
| R432 API-D08-final — Finalize and publish: Interaction & Shared State | R430 R431 R496 | — | R433 R447 R466 R468 | — |
| R433 API-D09-draft — Draft and research: Preemptible Lua Runtime | R432 R488 R411 R418 | — | R434 R435 R497 | — |
| R434 API-D09-planner-1 — Planner review 1: Preemptible Lua Runtime | R433 | — | R436 | — |
| R435 API-D09-runtime-1 — Runtime review 1: Preemptible Lua Runtime | R433 | — | R436 | — |
| R436 API-D09-refine — Refine after both first reviews: Preemptible Lua Runtime | R434 R435 R497 | — | R437 R438 R498 | — |
| R437 API-D09-planner-2 — Planner review 2: Preemptible Lua Runtime | R436 | — | R439 | — |
| R438 API-D09-runtime-2 — Runtime review 2: Preemptible Lua Runtime | R436 | — | R439 | — |
| R439 API-D09-final — Finalize and publish: Preemptible Lua Runtime | R437 R438 R498 | — | R440 R466 | — |
| R440 API-D10-draft — Draft and research: Native Linking & Module Packaging | R439 R479 R488 R418 | — | R441 R442 R499 | — |
| R441 API-D10-planner-1 — Planner review 1: Native Linking & Module Packaging | R440 | — | R443 | — |
| R442 API-D10-runtime-1 — Runtime review 1: Native Linking & Module Packaging | R440 | — | R443 | — |
| R443 API-D10-refine — Refine after both first reviews: Native Linking & Module Packaging | R441 R442 R499 | — | R444 R445 R500 | — |
| R444 API-D10-planner-2 — Planner review 2: Native Linking & Module Packaging | R443 | — | R446 | — |
| R445 API-D10-runtime-2 — Runtime review 2: Native Linking & Module Packaging | R443 | — | R446 | — |
| R446 API-D10-final — Finalize and publish: Native Linking & Module Packaging | R444 R445 R500 | — | R447 R454 R462 R468 | — |
| R447 API-D11-draft — Draft and research: Browser Configuration & Validation | R446 R418 R425 R432 | — | R448 R449 R501 | — |
| R448 API-D11-planner-1 — Planner review 1: Browser Configuration & Validation | R447 | — | R450 | — |
| R449 API-D11-runtime-1 — Runtime review 1: Browser Configuration & Validation | R447 | — | R450 | — |
| R450 API-D11-refine — Refine after both first reviews: Browser Configuration & Validation | R448 R449 R501 | — | R451 R452 R502 | — |
| R451 API-D11-planner-2 — Planner review 2: Browser Configuration & Validation | R450 | — | R453 | — |
| R452 API-D11-runtime-2 — Runtime review 2: Browser Configuration & Validation | R450 | — | R453 | — |
| R453 API-D11-final — Finalize and publish: Browser Configuration & Validation | R451 R452 R502 | — | R454 R467 R468 | — |
| R454 API-D12-draft — Draft and research: Distributed Processing & Deployment | R453 R411 R418 R446 | — | R455 R456 R503 | — |
| R455 API-D12-planner-1 — Planner review 1: Distributed Processing & Deployment | R454 | — | R457 | — |
| R456 API-D12-runtime-1 — Runtime review 1: Distributed Processing & Deployment | R454 | — | R457 | — |
| R457 API-D12-refine — Refine after both first reviews: Distributed Processing & Deployment | R455 R456 R503 | — | R458 R459 R504 | — |
| R458 API-D12-planner-2 — Planner review 2: Distributed Processing & Deployment | R457 | — | R460 | — |
| R459 API-D12-runtime-2 — Runtime review 2: Distributed Processing & Deployment | R457 | — | R460 | — |
| R460 API-D12-final — Finalize and publish: Distributed Processing & Deployment | R458 R459 R504 | — | R461 R462 R463 R464 R465 R466 R467 R468 | — |
| R461 API-V01 — Direct shared windows without mandatory leases | R460 R383 R418 | — | R463 R464 R467 R468 | — |
| R462 API-V02 — One native voice kernel, multiple contexts | R460 R390 R479 R446 | — | R463 R468 | — |
| R463 API-V03 — One MIDI window across the processing chain | R460 R383 R390 R479 R461 R462 | — | R468 | — |
| R464 API-V04 — Whole-range asynchronous DMA streaming | R460 R383 R488 R411 R425 R461 | — | R465 R467 R468 | — |
| R465 API-V05 — SD SPI versus native SD 4-bit | R460 R411 R425 R464 | — | — | R468 |
| R466 API-V06 — Suspend and resume Lua only | R460 R488 R418 R432 R439 | — | — | R468 |
| R467 API-V07 — Two-core scheduling and SRAM/DMA placement | R460 R383 R411 R418 R425 R453 R461 R464 | — | — | R468 |
| R468 API-V08 — Minimal composition using finalized contracts | R460 R383 R390 R479 R488 R411 R418 R425 R432 R446 R453 R461 R462 R463 R464 | R465 R466 R467 | — | — |
| R470 API-D03-audit — Processing inventory and generality audit | R383 R390 R397 R404 | — | R471 R480 | — |
| R471 API-D03R-draft — Draft and research: Processing ABI, Instances & Voices | R390 R383 R470 R397 | — | R472 R473 R474 | — |
| R472 API-D03R-planner-1 — Planner review 1: Processing ABI, Instances & Voices | R471 | — | R475 | — |
| R473 API-D03R-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices | R471 | — | R475 | — |
| R474 API-D03R-consumer-1 — Independent consumer 1 for D03 | R471 | — | R475 | — |
| R475 API-D03R-refine — Refine after both first reviews: Processing ABI, Instances & Voices | R472 R473 R474 | — | R476 R477 R478 | — |
| R476 API-D03R-planner-2 — Planner review 2: Processing ABI, Instances & Voices | R475 | — | R479 | — |
| R477 API-D03R-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices | R475 | — | R479 | — |
| R478 API-D03R-consumer-2 — Independent consumer 2 for D03 | R475 | — | R479 | — |
| R479 API-D03R-final — Finalize and publish: Processing ABI, Instances & Voices | R476 R477 R478 | — | R412 R440 R462 R463 R468 R480 | — |
| R480 API-D04R-draft — Draft and research: Callable Libraries | R479 R383 R470 R404 | — | R481 R482 R483 | — |
| R481 API-D04R-planner-1 — Planner review 1: Callable Libraries | R480 | — | R484 | — |
| R482 API-D04R-runtime-1 — Runtime review 1: Callable Libraries | R480 | — | R484 | — |
| R483 API-D04R-consumer-1 — Independent consumer 1 for D04 | R480 | — | R484 | — |
| R484 API-D04R-refine — Refine after both first reviews: Callable Libraries | R481 R482 R483 | — | R485 R486 R487 | — |
| R485 API-D04R-planner-2 — Planner review 2: Callable Libraries | R484 | — | R488 | — |
| R486 API-D04R-runtime-2 — Runtime review 2: Callable Libraries | R484 | — | R488 | — |
| R487 API-D04R-consumer-2 — Independent consumer 2 for D04 | R484 | — | R488 | — |
| R488 API-D04R-final — Finalize and publish: Callable Libraries | R485 R486 R487 | — | R405 R412 R426 R433 R440 R464 R466 R468 | — |
| R489 API-D05-consumer-1 — Independent consumer 1 for D05 | R405 | — | R408 | — |
| R490 API-D05-consumer-2 — Independent consumer 2 for D05 | R408 | — | R411 | — |
| R491 API-D06-consumer-1 — Independent consumer 1 for D06 | R412 | — | R415 | — |
| R492 API-D06-consumer-2 — Independent consumer 2 for D06 | R415 | — | R418 | — |
| R493 API-D07-consumer-1 — Independent consumer 1 for D07 | R419 | — | R422 | — |
| R494 API-D07-consumer-2 — Independent consumer 2 for D07 | R422 | — | R425 | — |
| R495 API-D08-consumer-1 — Independent consumer 1 for D08 | R426 | — | R429 | — |
| R496 API-D08-consumer-2 — Independent consumer 2 for D08 | R429 | — | R432 | — |
| R497 API-D09-consumer-1 — Independent consumer 1 for D09 | R433 | — | R436 | — |
| R498 API-D09-consumer-2 — Independent consumer 2 for D09 | R436 | — | R439 | — |
| R499 API-D10-consumer-1 — Independent consumer 1 for D10 | R440 | — | R443 | — |
| R500 API-D10-consumer-2 — Independent consumer 2 for D10 | R443 | — | R446 | — |
| R501 API-D11-consumer-1 — Independent consumer 1 for D11 | R447 | — | R450 | — |
| R502 API-D11-consumer-2 — Independent consumer 2 for D11 | R450 | — | R453 | — |
| R503 API-D12-consumer-1 — Independent consumer 1 for D12 | R454 | — | R457 | — |
| R504 API-D12-consumer-2 — Independent consumer 2 for D12 | R457 | — | R460 | — |
| R505 CPP-L01 — Integrated named headers, provenance and CMake package | — | — | R507 R508 R510 R512 | — |
| R506 CPP-L02 — Editorial style guide, terminology policy and review checklist | — | — | R510 | — |
| R507 CPP-L03 — API extraction, documentation model and coverage tooling | R505 | — | R511 | — |
| R508 CPP-L04 — Independent migration of existing compiled examples | R505 | — | R512 R514 | — |
| R509 CPP-L05 — Initial bibliography, credits registry and license inventory | — | — | R511 | — |
| R510 CPP-L06 — Shared glossary, context resolution and preview data | R505 R506 | — | R511 | — |
| R511 CPP-L07 — Documentation website, navigation, search and interactive previews | R507 R510 R509 | — | R513 | — |
| R512 CPP-L08 — Integrated library regression checks against approved evidence | R505 R508 | — | R515 | — |
| R513 CPP-L09 — Complete Windows API documentation and class pages | R511 | — | R515 | — |
| R514 CPP-L10 — Interactive history, lookahead and delay examples | R508 | — | R515 | — |
| R515 CPP-L11 — Mandatory editorial pass over the complete pilot | R513 R514 R512 | — | R516 | — |
| R516 CPP-L12 — Technical validation, accessibility and independent usability review | R515 | — | — | — |
| R518 CPP-P01 — Declaration ownership | — | — | R522 | — |
| R519 CPP-P02 — Independent narrative | — | — | R522 | — |
| R520 CPP-P03 — Musical instructions | — | — | R522 | — |
| R521 CPP-P04 — Glossary and editorial training | — | — | R522 | — |
| R522 CPP-P05 — Rendered guide integration | R518 R519 R520 R521 | — | R523 | — |
| R523 CPP-P06 — Developmental editing | R522 | — | R524 R525 | — |
| R524 CPP-P07 — Unassisted reader | R523 | — | R525 | — |
| R525 CPP-P08 — Independent release audit | R523 R524 | — | R517 | — |
| R517 CPP-L13 — Local pilot publication and acceptance checkpoint | R525 | — | — | — |
| R526 CPP-A01 — Cold reading baseline | — | — | R529 | — |
| R527 CPP-A02 — Instruction audit and reusable editorial training | — | — | R529 | — |
| R528 CPP-A03 — Visual judgment and teaching aids | — | — | R529 | — |
| R529 CPP-A04 — Rewrite instructions and assemble | R526 R527 R528 | — | R530 | — |
| R530 CPP-A05 — Read the assembled pages and edit | R529 | — | R531 | — |
| R531 CPP-A06 — Fresh reader comparison | R530 | — | R534 | — |
| R534 CPP-A09 — Correct Ticket and Track guidance | R531 | — | R535 | — |
| R535 CPP-A10 — Read corrected pages independently | R534 | — | R532 | — |
| R532 CPP-A07 — Independent review of clarity and behavior | R535 | — | R533 | — |
| R533 CPP-A08 — Local review checkpoint | R532 | — | — | — |
| R536 CPP-B01 — Purpose before examples | — | — | R540 | — |
| R537 CPP-B02 — Audit implicit decisions | — | — | R540 | — |
| R538 CPP-B03 — Arithmetic profiles and v1 | — | — | R540 | — |
| R539 CPP-B04 — Movement and coherent releases | — | — | R540 | — |
| R540 CPP-B05 — Independent editorial review | R536 R537 R538 R539 | — | R541 | — |
| R541 CPP-B06 — Grill with Docs decision checkpoint | R540 | — | — | — |
| R542 CFG-C01 — Hardware Designer and user journey | — | — | R545 | — |
| R543 CFG-C02 — Hardware feasibility and independent checks | — | — | R545 | — |
| R544 CFG-C03 — SD setup library and recovery | — | — | R545 | — |
| R545 CFG-C04 — Independent workflow review | R542 R543 R544 | — | R546 | — |
| R546 CFG-C05 — Voice discussion checkpoint | R545 | — | R547 | — |
| R547 CFG-H01 — Profile and design examples | R546 | — | R548 R549 R550 | — |
| R548 CFG-H02 — First usable editor | R547 | — | R551 | — |
| R549 CFG-H03 — Catalogue and portable files | R547 | — | R551 | — |
| R550 CFG-H04 — Independent fixtures | R547 | — | R551 | — |
| R551 CFG-H05 — Catalogue demo checkpoint | R548 R549 R550 | — | R552 R553 | — |
| R552 CFG-H06 — Connection feasibility | R551 | — | R554 | — |
| R553 CFG-H07 — Bus and wiring editor | R551 | — | R554 | — |
| R554 CFG-H08 — Independent wiring replay | R552 R553 | — | R555 R556 | — |
| R555 CFG-H09 — Reusable assemblies | R554 | — | R557 | — |
| R556 CFG-H10 — Assembly checklist | R554 | — | R557 | — |
| R557 CFG-H11 — Independent end-to-end replay | R555 R556 | — | R558 | — |
| R558 CFG-H12 — Offline milestone review | R557 | — | R559 R560 R561 | — |
| R559 CFG-H13 — Bus validation and routing | R558 | — | R562 | — |
| R560 CFG-H14 — Board catalogue and example designs | R558 | — | R562 | — |
| R561 CFG-H15 — Mobile selection and bus workflow | R558 | — | R562 | — |
| R562 CFG-H16 — Independent expanded hardware replay | R559 R560 R561 | — | R563 | — |
| R563 CFG-H17 — Catalogue integration and release | R562 | — | R564 R565 R566 | — |
| R564 CFG-H18 — Flexible PIO and shared TDM | R563 | — | R567 | — |
| R565 CFG-H19 — Board catalogue | R563 | — | R567 | — |
| R566 CFG-H20 — Stack composer | R563 | — | R567 | — |
| R567 CFG-H21 — Integration and replay | R564 R565 R566 | — | R568 | — |
| R568 CFG-H22 — Connected diagrams and portable hardware designs | R567 | — | R569 | — |
| R569 CFG-H23 — USB ports and conditional hardware routing | R568 | — | R570 | — |
| R570 CFG-H24 — Trace mux branches and show Compute processors | R569 | — | R571 | — |
| R571 CFG-H25 — Compact workspace and Compute debug paths | R570 | — | R572 R573 R574 R575 | — |
| R572 CFG-F01 — Factory discovery and specialized profiles | R571 | — | R576 | — |
| R573 CFG-F02 — Independent hardware input audit | R571 | — | R576 | — |
| R574 CFG-F03 — Engine timing and resource feasibility | R571 | — | R576 | — |
| R575 CFG-F04 — Boot, modules and recovery | R571 | — | R576 | — |
| R576 CFG-F05 — Independent challenge before the interview | R572 R573 R574 R575 | — | R577 | — |
| R577 CFG-F06 — Firmware Designer discussion checkpoint | R576 | — | R578 R579 R580 R581 | — |
| R578 CFG-H26 — Recognize installed PCB and stack paths | R577 | — | R582 | — |
| R579 CFG-H27 — Declare the Wired R9 verification design | R577 | — | R582 | — |
| R580 CFG-H28 — Bounded diagnostic for the wired pair | R577 | — | R582 | — |
| R581 CFG-H29 — Check the connected bench and implement hardware verification | R577 | — | R582 | — |
| R582 CFG-H30 — Independently replay hardware checks | R578 R579 R580 R581 | — | R583 | — |
| R583 CFG-H31 — Release Hardware Designer verification | R582 | — | — | — |
| R32 Play the whole rig from the APC without a computer | R11 R14 R15 R17 R19 R20 R21 R22 R23 R25 R26 R27 R28 R29 R30 R31 R33 R34 R35 R36 R39 R45 R51 R63 R64 R65 R66 R69 R70 R74 R75 R76 R77 R78 R79 R80 R81 R82 R83 R84 R85 R86 R87 R88 R89 R90 R91 R92 R93 R94 R95 R96 R97 R98 R99 R100 R101 R102 R103 R104 R105 R106 R107 R108 R109 R110 R111 R112 R113 R114 R115 R116 R117 R118 R119 R120 R121 R122 R123 R124 R125 R126 R127 R128 R129 R130 R131 R132 R133 R134 R135 R136 R137 R138 R139 R140 R141 R142 R143 R144 R145 R146 R171 R185 | — | — | — |
