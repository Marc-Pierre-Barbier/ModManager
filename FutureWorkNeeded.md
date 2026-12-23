* Add tests
* Plugin conflict solver. (maybe forking loot ?)
* Show missing plugins
* Ask users where the data folder is when no esp/bsa is found
* Not storing disabled steam libraries
* Follow the loot loadorder convention
* Use https://raw.githubusercontent.com/loot/skyrimse/v0.29/masterlist.yaml to hide vanilla masters
* Show files overriden count in the mod menu
* Add confirm window for deleting mod
* Add popup to explain freeze when adding mod
* Add caching to modfs (Massive performance impact expected), lookups responsible for most of our slowness
* Use notifiers to do cache invalidation
* Evaluate a symlink deployer for performance (will need to find a solution to maintain the Copy on Write behavior)
