"use strict";

const contracts = [...document.querySelectorAll("#contracts [data-contract]")];
const count = document.querySelector("#contract-count");

async function isPublished(id) {
  const response = await fetch(`./${id}/`, {
    method: "HEAD",
    cache: "no-store",
    redirect: "error",
  });
  if (response.status === 404 || response.status === 410) return false;
  if (!response.ok || !response.headers.get("Content-Type")?.includes("text/html")) {
    throw new Error("Contract availability could not be checked");
  }
  return true;
}

function download(path, label) {
  const link = document.createElement("a");
  link.href = path;
  link.download = "";
  link.textContent = label;
  return link;
}

async function refresh(row) {
  const id = row.dataset.contract;
  // A published revision supersedes the original in the catalogue.
  const revision = `${id}R`;
  let published = null;
  if (await isPublished(revision)) {
    published = revision;
  } else if (await isPublished(id)) {
    published = id;
  }
  const title = row.querySelector(".contract-title");
  const status = row.querySelector(".contract-status");
  const label = title.textContent;
  row.toggleAttribute("data-published", published !== null);
  row.querySelector("b").textContent = published ?? id;
  if (!published) {
    title.textContent = label;
    status.textContent = "Awaiting publication";
    return;
  }
  const base = `./${published}/`;
  const page = document.createElement("a");
  page.href = base;
  page.textContent = label;
  title.replaceChildren(page);
  status.replaceChildren(
    "Published · ", download(base + "contract.hpp", "Header ↓"), " · ",
    download(base + "examples.cpp", "Example ↓"),
  );
}

Promise.allSettled(contracts.map(refresh)).then(() => {
  const published = contracts.filter(row => row.hasAttribute("data-published")).length;
  count.textContent = `${published} of ${contracts.length} published`;
});
