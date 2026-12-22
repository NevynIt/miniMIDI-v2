  for (const button of document.querySelectorAll("[data-pi]")) {
    button.onclick = async () => {
      const report = $("piReport");
      if (!session || session.sim) {
        report.textContent = "Connect a PiZero running Studio146 first.";
        return;
      }
      let line = button.dataset.pi;
      if (line === "role connect" && !confirm("Wired peer and 3.3 V pull-ups checked?")) return;
      if (line === "play") {
        if (!$("piPages").checkValidity() || !$("piVoices").checkValidity()) {
          report.textContent = "Use 4–32 pages and 1–8 voices.";
          return;
        }
        line += " " + $("piPatch").selectedIndex + " " + $("piPages").value + " " + $("piVoices").value;
      }
      report.textContent = line === "open" ? "Checking SD files…" : "Waiting for board…";
      button.disabled = true;
      try {
        const answer = await send(line);
        const health = await send("health");
        const bus = await send("bus");
        report.textContent = [answer, health, bus].join("\n");
      } catch (e) {
        report.textContent = e.message;
      } finally {
        button.disabled = false;
      }
    };
  }
