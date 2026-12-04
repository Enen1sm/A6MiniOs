#ifndef KEYBOARD_H
#define KEYBOARD_H

#define KEY_ESC    27

/* tombol navigasi dikembalikan sebagai nilai > 1000 */
#define KEY_LEFT   1001
#define KEY_RIGHT  1002
#define KEY_UP     1003
#define KEY_DOWN   1004
#define KEY_PGUP   1005
#define KEY_PGDN   1006
#define KEY_HOME   1007
#define KEY_END    1008

int keyboard_poll(void);

#endif
