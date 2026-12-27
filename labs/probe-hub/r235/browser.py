from playwright.sync_api import sync_playwright
import sys
with sync_playwright() as pw:
 b=pw.chromium.launch(args=['--mute-audio','--no-sandbox'])
 for width in [360,1280]:
  p=b.new_page(viewport=dict(width=width,height=900))
  p.goto(sys.argv[1]+'/#r235')
  assert p.locator('.brand').get_attribute('href')=='/minimidi'
  s=p.locator('#r235')
  images=[]
  for i in range(3):
   s.locator('button').nth(i).click()
   assert 'Frame '+str(i+81) in s.inner_text()
   images.append(s.locator('canvas').evaluate('e=>e.toDataURL()'))
  assert images[0]==images[2]!=images[1]
  s.locator('summary').click()
  assert s.locator('li').count()==4 and s.evaluate('e=>e.scrollWidth<=e.clientWidth')
  print(width,'PASS')
 b.close()
