import {instruments} from './labs/mmedia/r134/originals.js';
import {mkdirSync,writeFileSync} from 'node:fs';
mkdirSync('raw/Waves',{recursive:true});
for (const [name,data] of Object.entries(instruments()))
  writeFileSync('raw/'+name,data);
