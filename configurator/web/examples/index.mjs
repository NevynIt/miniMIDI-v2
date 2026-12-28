import {read} from '../model/index.mjs'

export async function example(getText = async url => {
  const response = await fetch(url)
  if (!response.ok) throw new Error('Cannot open ' + url)
  return response.text()
}) {
  const file = async (name, kind = 'hardware-profile') =>
    read(await getText(new URL(name + '.yaml', import.meta.url)), kind)
  const [pico, oled, design] = await Promise.all([
    file('pico'), file('oled'), file('design', 'hardware-design')
  ])
  return {profiles: [pico, oled], design}
}
