// Older rig.js clients still request this URL. New clients must avoid it
// because some browsers have the original three-tab demo cached here.
export { createApcControls as controller } from './apc-controls.js'
