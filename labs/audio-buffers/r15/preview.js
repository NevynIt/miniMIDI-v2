sound.preview(document.getElementById('q8'), 'tape',
  'Four times slower. A low melody plays forward and a higher one runs backwards. Each head goes quiet on its logged read misses.',
  () => {
    const mask = document.getElementById('q8').checked ? misses[0] : misses[1];
    const page = 1920; // 10 ms at 48 kHz stretched to 40 ms
    const mix = new Float32Array(mask.length * page);
    for (const head of [0, 1]) {
      const phrase = head ? [...keys].reverse() : keys;
      const pcm = sound.notes(phrase.map((key, i) => [i * .2, key - (head ? 0 : 12), .2, .14]));
      mask.forEach((value, i) => {
        if (value & (1 << head)) return;
        for (let j = 0; j < page; j++) {
          const index = i * page + j;
          const fadeIn = mask[i-1] & (1 << head) ? j / 144 : 1;
          const fadeOut = mask[i+1] & (1 << head) ? (page-j) / 144 : 1;
          mix[index] += pcm[index] * Math.min(fadeIn, fadeOut);
        }
      });
    }
    return mix;
  });
