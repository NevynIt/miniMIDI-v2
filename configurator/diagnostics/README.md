# Verify the display and the link between Alpha and Charlie

The first Hardware Designer checks cover the [Wired R9 bench](../../labs/environment/BENCH.md). Alpha is a WeAct RP2350B and Charlie is a YD-RP2040. The programs check the identities of these specific units. A different board of the same model needs its own reviewed configuration and build. No test scans for unknown devices or tries alternate pins.

To see the results without connecting hardware, open the [saved run](https://ai.dweomyr.it/minimidi/configurator/?example=wired&view=results). To record a new check, start with [the wiring design](https://ai.dweomyr.it/minimidi/configurator/?example=wired). This leaves every jumper unconfirmed.

## Run on the assigned bench

1. Confirm the current [assignment and handback](../../labs/orchestration/rounds/README.md). Check the physical USB paths and full board identifiers. Follow the [bench guide](../../labs/environment/BENCH.md) before and after the test. The browser only sees boards connected to its own computer.
2. Open **Verify**. If the matching H28 diagnostic already answers on that board, proceed to identification. Otherwise open **Load the diagnostic in RAM**. Load the [Alpha](../web/verification/h28-A.uf2) or [Charlie](../web/verification/h28-C.uf2) file onto the corresponding board in BOOTSEL, one target at a time. Both images run from RAM until reset. Leave the probe and the other boards alone.
3. In a desktop browser with Web Serial on HTTPS or localhost, select **Identify Alpha**. For TDM also select **Identify Charlie**. Each selection reads the board identity, checks the role, build and UID, then closes the port. Testing repeats the identity check.
4. Compare the wiring with the displayed pin list. Choose **I checked these wires** only for the test you can confirm. You can also mark individual signals in **Checklist**.
5. For the OLED, choose **Show OLED pattern**. Alpha writes to address 0x3C over GP36 and GP37. Look for one bright half and an outline around the other half. The display turns off after ten seconds. In **Manual check**, select the screen and describe what you saw. Record a failure if the screen stayed dark, even if the device acknowledged the writes.
6. For TDM, choose **Test TDM link**. Charlie waits first. Alpha supplies bit clock on GP8 and frame sync on GP9. The processors exchange different changing markers on GP4 and GP5. Both must receive 128 frames with zero errors. This slow test checks wiring. Testing audio at 48 kHz requires a separate run.
7. Save the design. Review any failure in **Handoff** before using the device. Close serial clients and repeat the probe idle check when releasing the bench.

## Bring a result to another computer or phone

With Python 3 and pyserial on the bench computer, set `ALPHA` and `CHARLIE` to the freshly identified serial paths. The first command only requests the two identities. Run the second after checking the leads. Omit a test flag to skip that peripheral.

```sh
python3 diagnostics/check.py --alpha "$ALPHA" --charlie "$CHARLIE"
python3 diagnostics/check.py --alpha "$ALPHA" --charlie "$CHARLIE" \
  --confirm-wired-r9 --oled --tdm > wired-r9.json
```

Open the matching design, confirm its wiring and choose **Import diagnostic report**. The report carries the measurement time and counters. It contains no serial numbers or images. Import only a report whose origin you know. It cannot prove which physical assembly is in front of you now.

The [recorded report](../evidence/H29/wired-r9.json) can reproduce the serial results offline. A manual observation is saved separately in the project.

## Rebuild

Run `bash diagnostics/build.sh` from `configurator/` with the Pico SDK and Arm toolchain described in [H28](../evidence/H28.md). Compare the RAM UF2s in `/tmp/h28/A/` and `/tmp/h28/C/` with the downloads. Each ELF has a single loadable segment in SRAM starting at 0x20000000. The [physical run](../evidence/H29.md) used the same program payloads through picotool. Keep the pin, identity and timeout checks when adapting the probe to a different setup.
