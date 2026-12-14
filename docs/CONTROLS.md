# Controls

| | Controller | Keyboard |
|---|---|---|
| Walk | D-pad, left stick | A / D, Left / Right |
| Jump (joystick up) | B / Circle, Y / Triangle, and up on the D-pad or stick | W, Up, Shift |
| Crouch (joystick down) | down on the D-pad or stick | S, Down |
| Fire | A / Cross, X / Square | Space, Ctrl, Enter |
| The port's pause menu | Start | Esc |
| Fullscreen | | F11, Alt+Enter |
| SID 6581 / 8580 | | F10 |
| Problem report (saves the machine state) | | F12 |

On a C64, Sly Spy is played with a joystick in port 2 throughout: fire starts the game on the title; on the
"security clearance code" screen, left and right choose a digit and fire takes it (three digits: your agent number);
fire goes on from the briefing.

All bindings are in `slyspy.ini`: `[keyboard]` takes SDL key names, `[controller]` takes SDL button names
(`a b x y back start leftshoulder rightshoulder dpup dpdown dpleft dpright lt rt`, and also `Cross Circle Square
Triangle LB RB LT RT`). Several per action, separated by commas.
