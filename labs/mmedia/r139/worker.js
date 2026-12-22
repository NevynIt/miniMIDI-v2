import { render } from "./reference.mjs";

onmessage = ({ data }) => {
  try {
    const mix = render(...data);
    postMessage(
      mix,
      mix.pcm.map((x) => x.buffer),
    );
  } catch (error) {
    postMessage({ error: error.message });
  }
};
