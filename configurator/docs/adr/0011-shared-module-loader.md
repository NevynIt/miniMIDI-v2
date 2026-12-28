# Share the dynamic loader between rack modules and temporary services

Use the same dynamic loading mechanism for rack modules and one-shot services. A rack module stays available while in use. A temporary service performs a task, hands its result to the caller and releases its code and working memory. Any retained result must remain valid after unloading.

Rack compatibility checking is the first candidate. The resident loader must be able to load a service without requiring that service to load itself. The memory strategy, cost and availability on devices without SD remain to be evaluated as described in [the compatibility review](0006-reusable-profiles-and-songs.md).
