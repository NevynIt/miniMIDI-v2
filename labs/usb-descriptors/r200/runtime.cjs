// Evaluate only our own built scripts. User ZIPs enter as data.
const fs = require("node:fs");
const parts = fs.readFileSync("r198/site/index.html", "utf8").split("<script>");
const load = new Function(
  "module",
  "exports",
  parts[1].split("</script>")[0] +
    "\n" +
    parts[2].split("// DESK")[0] +
    "\nreturn {fflate,renderScene,read,wave,scenes,example,copper,schedule,clock}",
);
module.exports = load(undefined, undefined);
