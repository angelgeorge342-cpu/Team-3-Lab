/**
 * @file    config.h
 * @brief   Selects which job this board does.
 *
 * Both boards run the same project. Build it once with
 *     BOARD_ROLE = ROLE_CONTROLLER   for the board connected to PuTTY
 *                                    that sends commands (I2C master)
 * and once with
 *     BOARD_ROLE = ROLE_RESPONDER    for the board that carries out the
 *                                    commands (I2C slave, address 0x42)
 *
 * Change the line below, build, and flash each board with its own build.
 * (The Makefile sets BOARD_ROLE itself and builds both versions.)
 */
#ifndef CONFIG_H
#define CONFIG_H

#define ROLE_CONTROLLER  1
#define ROLE_RESPONDER   2

#ifndef BOARD_ROLE
#define BOARD_ROLE  ROLE_CONTROLLER     /* <-- change to ROLE_RESPONDER for board B */
#endif

#endif /* CONFIG_H */
