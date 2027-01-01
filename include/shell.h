#ifndef C1OS_SHELL_H
#define C1OS_SHELL_H

/* M6: interactive serial shell. Reads a line from UART0 (echoes,
 * handles backspace), dispatches commands:
 *   help / clear / fill <rrggbb> / reboot
 * Never returns until "reboot". */

void shell_run(void);

#endif /* C1OS_SHELL_H */
