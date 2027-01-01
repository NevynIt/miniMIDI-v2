import {stackGraph} from './model/stack-graph.mjs'
export {expansionNames} from './model/stack-graph.mjs'
import { normalizeAssembly } from './model/assembly.mjs'

export function buildStack(recipe, profiles) {
  const result = stackGraph(recipe, profiles)
  normalizeAssembly(result.design)
  return result
}
