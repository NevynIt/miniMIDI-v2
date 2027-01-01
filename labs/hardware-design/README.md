# Hardware Design Lab

[Board guide on Labs](https://ai.dweomyr.it/minimidi/configurator/hardware-design/) · [Assignment](BRIEF.md) · [Design principles](../../docs/design-principles.md) · [Board research](../../docs/board-survey.md)

Hardware Designer hosts this static guide through its [existing authenticated route](../../configurator/HOST.md). **Board guide** opens a new tab to preserve edits. The lab has no separate port.

From the repository root, run `python3 labs/hardware-design/publish.py` with Python Markdown 3.11.5. Update the product records in that script when changing the survey snapshot. The build reads the two English documents and [page template](research.html), and refreshes the HTML and CSV in [the web directory](../../configurator/web/hardware-design/). Publish only that directory alongside the Designer navigation link. No firmware, design files or device access are needed.

On the running site check the navigation from Hardware Designer, the index link, narrow screens and the CSV. Filtering Bridge by Waveshare should show two cards. The lower price is USD 4.99 at the January 2027 snapshot.
