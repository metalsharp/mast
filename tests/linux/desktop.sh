# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
# desktop.sh CASE: windows, sound and graphics, inside the Linux system. Each says what was wrong, or nothing.
case $1 in
click) # a program of X11's own libraries: a button that is pressed
  command -v xmessage > /dev/null || { echo "left out: no xmessage"; exit 0; }
  xmessage -buttons Yes:3,No:4 'Is it here?' & p=$!
  ./screen wait 1 sleep 300 || exit 1
  at=$(./screen list); x=${at%%,*}; y=${at#*,}; y=${y%% *}
  ./screen move $((x + 18)) $((y + 47)) sleep 100 click 1
  wait $p; [ $? = 3 ] || { echo "FAIL: the button wasn't pressed"; exit 1; } ;;
gl)
  ./gpu gl & p=$!
  ./screen wait 1 sleep 700 || exit 1
  at=$(./screen list); x=${at%%,*}; y=${at#*,}; y=${y%% *}
  color=$(./screen color $((x + 160)) $((y + 120)))
  wait $p || { echo "FAIL: OpenGL"; exit 1; }
  [ "$color" = 3366cc ] || { echo "FAIL: the window shows $color"; exit 1; } ;;
vulkan) ./gpu vulkan || { echo "FAIL: Vulkan"; exit 1; } ;;
cube)
  command -v vkcube > /dev/null || { echo "left out: no vkcube"; exit 0; }
  vkcube --c 300 & p=$!
  ./screen wait 1 colors 100 || exit 1
  wait $p ;;
gears)
  command -v glxgears > /dev/null || { echo "left out: no glxgears"; exit 0; }
  glxgears > /dev/null &
  ./screen wait 1 colors 50 ;;
sound) ./tone simple && ./tone ;;
d3d*)
  ./d3d ${1#d3d} & p=$!
  ./screen wait 1 sleep 100 || exit 1
  at=$(./screen list); x=${at%%,*}; y=${at#*,}; y=${y%% *}
  # The first picture comes when the engine has begun, which can take some seconds.
  i=0
  while [ $((i += 1)) -le 40 ]; do
    color=$(./screen color $((x + 160)) $((y + 120)))
    [ "$color" = 3366cc ] && break
    ./screen sleep 200
  done
  wait $p || { echo "FAIL: Direct3D"; exit 1; }
  [ "$color" = 3366cc ] || { echo "FAIL: the window shows $color"; exit 1; } ;;
sdl)
  export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:$PWD      # run.sh puts MAST_LINUX_SDL there
  ./pad sdl.txt sdl ;;
esac
