// A, B and C sound D, A and F throughout the timing views. Additional
// simulated writers continue through the same D minor pentatonic scale.
function voice(board) {
  const i = typeof board === 'number' ? board : board.charCodeAt(0) - 65;
  return [50,57,65,60,67,62,69,77,72,79,74,81,89,84,91,86][i];
}

// Spread one frame over two seconds. Each PCM field strikes a note at
// its real bit offset. Sync plays a bass pulse even in an ungranted frame.
function frameNotes(fields, start = 0, seconds = 2) {
  const unit = seconds / 256;
  return fields.map(([pos, width, board, sync]) =>
    [start + unit * pos, sync ? 38 : voice(board), width * unit, sync ? .21 : .17]);
}
