/** Offline consumer of one Hardware Designer download, independent of the editor and library. */
import { readFile } from 'node:fs/promises'
import { readDesign } from './web/files.mjs'
import { firmwareInput } from './web/model/hardware.mjs'

try {
  const file = process.argv[2]
  if (!file) throw Error('Usage: node firmware-input.mjs design.yaml')
  const result = firmwareInput(
    await readDesign(new Blob([await readFile(file)])),
  )
  delete result.design.extensions?.portLayout
  process.stdout.write(JSON.stringify(result, null, 2) + '\n')
  if (result.requiresReview) {
    process.stderr.write(
      'Review the reported differences before assigning resources.\n',
    )
    process.exitCode = 2
  }
} catch (error) {
  process.stderr.write(error.message + '\n')
  process.exitCode = 1
}
