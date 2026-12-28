# Hardware Designer on Labs

Publish [Hardware Designer](https://ai.dweomyr.it/minimidi/configurator/) alongside the C++ guide in the authenticated miniMIDI Labs index. Follow the existing Caddy route for `/minimidi/cpp/`, including its access policy.

The Labs container serves the live primary checkout at `/workspace/miniMIDI-v2/configurator/web` on port **8115**. Use the same upstream host as the C++ guide with port 8115. Check connectivity from Caddy’s network first. A container listener alone does not establish a host loopback binding. Keep the existing container running and use the same network path as the guide. The web files stay in the shared checkout.

Redirect `/minimidi/configurator` to `/minimidi/configurator/` and strip the prefix before proxying. The upstream receives `/`, `/app.mjs`, `/model/index.mjs` and `/standard.zip`. Preserve the other Labs routes. Validate the Caddy configuration before reloading it.

## Check the result

1. Open the authenticated URL in a fresh browser session. The page title is **Hardware Designer · miniMIDI**. Confirm that scripts load as JavaScript and the library offers Pico and Pico 2.
2. Select Pico and an OLED. Confirm the display block shows the address and the YAML editor shows its profile. Download the original ZIP and check it contains 24 YAML files.
3. Open the page directly and activate the top-left miniMIDI link with Enter. It should return to `/minimidi`.
4. Confirm the normal Labs authentication policy still applies. Report the working URL or the specific failed check.

The [Labs entrypoint](../labs/environment/entrypoint.sh) includes the server. If it is absent, first verify that the port is free. From the primary checkout run `python3 -u -m http.server 8115 --bind 0.0.0.0 --directory configurator/web`. No firmware, hardware or device-control service is involved.

For the stack builder, serve the entire current web directory, including the inventory JSON, CSS, model modules and standard ZIP. Open **Build a miniMIDI stack**, try the example, and open **Parts** for Audio to verify the inventory loads through the same URL prefix.

The [two-stack example](https://ai.dweomyr.it/minimidi/configurator/?example=stack) uses the same upstream. Preserve the query string and serve the full `ports/` directory, `model/hardware.mjs`, `inventory/pads.mjs`, the inventory JSON files and `standard.zip` together. Confirm that **Trace GP20** highlights Processing and Audio. Open **GPIO** and check for two processors and 60 GPIOs. The Node reader runs locally, outside the served directory.

Open [USB routes on Processing](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=usb) and [the Pico 2 USB design](https://ai.dweomyr.it/minimidi/configurator/?example=usb). Preserve both query parameters. The first page should open on 1A. Toggle **High** and verify J1 loses its data path. Check that the [USB guide](https://ai.dweomyr.it/minimidi/configurator/model/usb.md) downloads from the same route.

[Open Compute](https://ai.dweomyr.it/minimidi/configurator/?example=compute) and check that U1 through U4 appear. [Trace the codec](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=codec) through both switches. The same static directory also serves the editable Pico 2 examples with [SPI](https://ai.dweomyr.it/minimidi/configurator/?example=pico) and [SDIO](https://ai.dweomyr.it/minimidi/configurator/?example=pico&card=sdio). These views use the existing server and keep the open project in the browser.
