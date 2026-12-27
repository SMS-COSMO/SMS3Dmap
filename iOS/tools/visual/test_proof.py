"""Run after proof.ps1. Requires Playwright and Chromium."""
import os
from export import ROOT
os.chdir(ROOT)
from pathlib import Path
from playwright.sync_api import sync_playwright
with sync_playwright() as pw:
 browser=pw.chromium.launch(headless=True,args=['--disable-background-networking'])
 page=browser.new_page(viewport={'width':1440,'height':920})
 errors=[]
 page.on("pageerror",lambda msg:errors.append(str(msg)))
 page.goto(Path("proof/index.html").resolve().as_uri())
 page.wait_for_load_state("load")
 assert page.locator('nav button').count()==16
 assert page.locator('a[href="Campus-B10.mp4"]').count()==1
 assert Path('proof/Campus-B10.mp4').stat().st_size>0
 page.keyboard.press('ArrowLeft')
 assert page.locator('#number').inner_text()=='16 / 16'
 page.keyboard.press('ArrowRight')
 assert page.locator('#number').inner_text()=='01 / 16'
 page.wait_for_function("Array.from(document.images).every(i=>i.complete&&i.naturalWidth>0)")
 page.screenshot(path='build/visual/proof.png',full_page=True)
 stage=page.locator('.stage').bounding_box()
 x=stage['x'];y=stage['y']+stage['height']/2
 page.mouse.move(x+stage['width']*.34,y)
 page.mouse.down()
 page.mouse.move(x+stage['width']*.8,y,steps=15)
 page.mouse.up()
 print('drag',page.input_value('#split'))
 assert float(page.input_value('#split'))>75
 page.click('#solo')
 assert page.input_value('#split')=='0'
 page.click('#compare')
 assert page.input_value('#split')=='50'
 for light in ('night','day'):
  page.click('#'+light)
  for i in range(16):
   page.locator('nav button').nth(i).click()
   page.wait_for_function("Array.from(document.images).every(i=>i.complete&&i.naturalWidth>0)",timeout=5000)
   assert ('night/' in page.get_attribute('#after','src'))==(light=='night')
  page.click('#smooth')
  for i in range(16):
   page.locator('nav button').nth(i).click()
   page.wait_for_function("Array.from(document.images).every(i=>i.complete&&i.naturalWidth>0)",timeout=6000)
   assert '-b10-smooth.png' in page.get_attribute('#after','src')
   assert '-b9.png' in page.get_attribute('#before','src')
  page.click('#smooth')
 page.set_viewport_size({'width':390,'height':844})
 page.click('#night')
 page.locator('nav button').nth(0).click()
 page.wait_for_function("Array.from(document.images).every(i=>i.complete&&i.naturalWidth>0)")
 page.click('#smooth')
 page.wait_for_function("Array.from(document.images).every(i=>i.complete&&i.naturalWidth>0)")
 page.screenshot(path='build/visual/mobile.png',full_page=True)
 print('mobile overflow',page.evaluate("document.documentElement.scrollWidth-innerWidth"))
 assert not errors and page.evaluate("document.documentElement.scrollWidth<=innerWidth")
 print('passed 16 day/night scenes and mobile layout')
 browser.close()
from PIL import Image
images=list(Path("proof").rglob('*.png'))
assert len(images)==96
for img in images:
 with Image.open(img) as frame:
  assert frame.size==(1600,900)
  frame.verify()
print(len(images),'images verified')
