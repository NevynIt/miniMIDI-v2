// The only persisted object is a complete, explicitly committed simulated card.
// A second tab with an older copy cannot silently replace a newer revision.
async function openNightCard(engine, show) {
  let db,
    revision = 0,
    queue = Promise.resolve();
  const fallback = () => {
    db?.close();
    db = null;
    show("Card in this tab only. Refresh clears it.");
  };
  let saved;
  try {
    db = await new Promise((ok, fail) => {
      const request = indexedDB.open("APC-Night8-R78-v1", 1);
      request.onupgradeneeded = () => request.result.createObjectStore("volume");
      request.onerror = request.onblocked = () => fail();
      request.onsuccess = () => ok(request.result);
    });
    saved = await new Promise((ok, fail) => {
      const r = db.transaction("volume").objectStore("volume").get(1);
      r.onerror = () => fail();
      r.onsuccess = () => ok(r.result);
    });
    show("Virtual card in this browser");
  } catch {
    fallback();
  }
  if (saved) {
    if (saved.bytes.length !== engine.card().length)
      throw new Error("Cannot read the saved virtual card.");
    engine.card().set(saved.bytes);
    revision = saved.version;
  }
  engine.boot(!saved);
  return () => {
    if (!db) return;
    const bytes = engine.card().slice();
    show("Writing this browser’s card…");
    queue = queue
      .then(
        () =>
          new Promise((done, fail) => {
            if (!db) {
              done();
              return;
            }
            const tx = db.transaction("volume", "readwrite");
            tx.oncomplete = () => {
              show("Saved in this browser");
              done();
            };
            tx.onabort = () => fail();
            const store = tx.objectStore("volume"),
              r = store.get(1);
            r.onsuccess = () => {
              if ((r.result?.version || 0) !== revision) {
                tx.oncomplete = done;
                fallback();
                show("Another tab saved first. Local changes stay in this tab.");
                return;
              }
              store.put({ version: ++revision, bytes }, 1);
            };
          })
      )
      .catch(fallback);
  };
}
