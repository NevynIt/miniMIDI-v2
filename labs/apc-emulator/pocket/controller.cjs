const babel=require('@babel/core'),fs=require('fs');
const source=fs.readFileSync('apc-key-25.js','utf8')
  .replace('bytes.at(-1)','bytes[bytes.length-1]').replace('e.code.at(-1)','e.code.slice(-1)')
  .replace('cap.style.setProperty("--light",','cap.style.setProperty("--light", !CSS.supports("color","color-mix(in srgb, red, blue)") ? color : ');
const build=babel.transformSync(source,{presets:[[require('@babel/preset-env'),{targets:{chrome:'65'},modules:false}]],comments:true});
process.stdout.write(build.code);
