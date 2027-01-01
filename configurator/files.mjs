import {read, validate, write} from './model/index.mjs'
import {archiveLimit, documentLimit, pack, unpack} from './catalogue/zip.mjs'

const profile = 'hardware-profile', design = 'hardware-design'

// A portable stack carries one netlist per board type. Profile limits stay small.
const fileLimit = kind => kind === design ? 8 * 1024 * 1024 : documentLimit
function limit(size, max) {
  if (size > max) throw new Error('File exceeds ' + max + ' bytes')
}

function parse(bytes, name, kind = profile) {
  try {
    limit(bytes.length, fileLimit(kind))
    return read(new TextDecoder('utf-8', {fatal: true}).decode(bytes), kind)
  } catch (error) {
    throw new Error(name + ': ' + error.message, {cause: error})
  }
}

function serialize(value, kind) {
  const bytes = new TextEncoder().encode(write(validate(value, kind)))
  limit(bytes.length, fileLimit(kind))
  return bytes
}

function library(profiles) {
  const seen = new Set()
  for (const p of profiles) {
    validate(p, profile)
    const key = p.id + '@' + p.revision
    if (seen.has(key)) throw new Error('Duplicate profile ' + key)
    seen.add(key)
  }
  return profiles
}

export async function standardLibrary() {
  const url = new URL('./standard.zip', import.meta.url)
  if (url.protocol === 'file:' && globalThis.process?.versions?.node) {
    const {readFile} = await import('node:fs/promises')
    return readLibrary(new Blob([await readFile(url)]))
  }
  const response = await fetch(url)
  if (!response.ok) throw new Error('Cannot load standard.zip (HTTP ' + response.status + ')')
  return readLibrary(await response.blob())
}

export async function readLibrary(file) {
  limit(file.size, archiveLimit)
  const bytes = new Uint8Array(await file.arrayBuffer())
  if (/\.zip$/i.test(file.name) || (bytes[0] === 80 && bytes[1] === 75))
    return library(await unpack(bytes, parse))
  return [parse(bytes, file.name ?? 'Profile')]
}

export async function writeLibrary(profiles) {
  return pack(library(profiles), p => serialize(p, profile))
}

export async function readDesign(file) {
  limit(file.size, fileLimit(design))
  return parse(new Uint8Array(await file.arrayBuffer()), file.name ?? 'Design', design)
}

export async function writeDesign(value) {
  return new Blob([serialize(value, design)], {type: 'application/yaml'})
}
