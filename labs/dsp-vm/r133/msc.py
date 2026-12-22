"""Apply to one private TinyUSB copy only."""
def protect(path):
    # Fail closed on a failed or short data transfer OR short status.
    # No new CBW after a malformed CSW, timeout, lost interface or mismatch.
    text=path.read_text()
    if 'R133 exact' in text: return
    old='  switch (p_msc->stage) {'
    assert text.count(old)==1
    path.write_text(text.replace(old,'''  // R133 exact lengths, in addition to the driver's command check.
  if (event != XFER_RESULT_SUCCESS ||
      (p_msc->stage == MSC_STAGE_DATA && xferred_bytes != cbw->total_bytes) ||
      (p_msc->stage == MSC_STAGE_STATUS && xferred_bytes != sizeof(*csw)))
    return false;
'''+old))
