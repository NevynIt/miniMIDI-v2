const {chromium}=require('playwright'),assert=require('node:assert/strict')
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio']})
 try{
 const p=await b.newPage({viewport:{width:375,height:800}})
 const errors=[]
 p.on('pageerror',e=>errors.push(e.message))
 p.setDefaultTimeout(3000)
 const root='http://127.0.0.1:8105/'
 await p.goto(root)
 await Promise.all([p.waitForURL('**/?headroom'),p.click('[href="?headroom"]')])
 assert.equal(await p.getAttribute('header a','href'),'/minimidi')
 for(const line of require('fs').readFileSync('evidence.txt','utf8').trim().split('\n')){
 if(!line.includes('peak_us'))continue
 const [device,rep,mode]=line.split(' ')[0].split('-')
 for(const [k,v] of Object.entries({device,rep,mode}))await p.selectOption('#'+k,v)
 const [,peak,low,lost]=line.match(/peak_us (\d+).*\((\d+), (\d+)\)$/)
 assert.equal(await p.textContent('#result'),lost+' lost frames · '+low+' B minimum · '+peak+' µs peak')
 }
 await p.fill('#ram','4');await p.fill('#step','33')
 assert((await p.textContent('#detail')).includes('46005'))
 assert.equal(await p.textContent('#size'),'4 KiB')
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 await p.goto(root+'?recover');assert((await p.title()).includes('Recover'))
 assert.deepEqual(errors,[])
 console.log('PASS 12 traces vs Python, mobile, controls, Labs link and R273')
 }finally{await b.close()}
})()
