import sys, asyncio
from playwright.async_api import async_playwright
async def main(src, out):
    async with async_playwright() as p:
        b = await p.chromium.launch(channel='chrome', args=['--allow-file-access-from-files'])
        pg = await b.new_page(viewport={'width':1920,'height':1080}, device_scale_factor=1)
        await pg.goto('file://'+src); await pg.wait_for_timeout(500)
        await pg.evaluate('document.fonts.ready')
        await pg.screenshot(path=out, full_page=False)
        await b.close()
asyncio.run(main(sys.argv[1], sys.argv[2]))
