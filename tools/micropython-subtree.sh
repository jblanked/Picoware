# !/bin/bash

picoware_dir="/Users/user/Desktop/Picoware"
cd $picoware_dir
git stash
git subtree pull --prefix=src/MicroPython/engine/pico-game-engine \
  https://github.com/jblanked/pico-game-engine.git dev --squash
git subtree pull --prefix=src/MicroPython/ghouls/Ghouls \
  https://github.com/jblanked/Ghouls.git dev --squash
git subtree pull --prefix=src/MicroPython/PicoGTA/PicoGTA \
  https://github.com/jblanked/PicoGTA.git master --squash
git stash pop