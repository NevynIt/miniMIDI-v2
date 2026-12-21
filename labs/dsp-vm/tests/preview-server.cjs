// On the shared host only the container IP serves the actual site. AudioWorklet
// needs a secure context and its module loads can bypass Playwright interception.
// Serve those same files on an ephemeral loopback port under their lab prefix.
const http = require('node:http')
module.exports = async function previewServer(upstream) {
  const prefix='/minimidi/dsp-vm/'
  const server=http.createServer(async(req,res)=>{
    const pathname=req.url.split('?')[0]
    const path=pathname.slice(prefix.length)
    if (!pathname.startsWith(prefix) || !/^(assets-[a-f0-9]+\/)?(examples\/)?[\w-][\w.-]*$/.test(path)) {
      res.writeHead(404).end()
      return
    }
    try {
      const src=await fetch(new URL(path,upstream))
      res.writeHead(src.status,{'Content-Type':src.headers.get('content-type')||'application/octet-stream'})
      res.end(Buffer.from(await src.arrayBuffer()))
    } catch (error) {
      res.destroy(error)
    }
  })
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve))
  return {url:new URL('http://127.0.0.1:'+server.address().port+prefix),close:()=>server.close()}
}
