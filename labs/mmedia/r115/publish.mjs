// MIT · Only the reviewed, reproducible public ZIP goes on the lab host.
// Do not serve the build directory, digests from a device or a mounted volume.
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { readFileSync, writeFileSync, renameSync } from "node:fs";
import { join } from "node:path";
import release from "./results/checks.json" with { type: "json" };
const payload = readFileSync(join(process.argv[2], "R115.zip"));
assert.equal(payload.byteLength, release.archiveBytes);
assert.equal(
  createHash("sha256").update(payload).digest("hex"),
  release.archiveSha256,
);
const tmp = "dist/.R115-" + process.pid;
writeFileSync(tmp, payload, { flag: "wx" });
renameSync(tmp, "dist/R115.zip");
console.log("Published dist/R115.zip", release.archiveSha256);
