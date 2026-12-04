#include "kernel.h"
#include "keyboard.h"
 
#define KBD_DATA   0x60
#define KBD_STATUS 0x64
 
static const char normal[] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n', 0, 'a','s',
    'd','f','g','h','j','k','l',';','\'','`', 0,'\\','z','x','c','v',
    'b','n','m',',','.','/', 0,'*', 0,' ', 0
};
 
static const char shifted[] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+','\b','\t',
    'Q','W','E','R','T','Y','U','I','O','P','{','}','\n', 0, 'A','S',
    'D','F','G','H','J','K','L',':','"','~', 0,'|','Z','X','C','V',
    'B','N','M','<','>','?', 0,'*', 0,' ', 0
};
 
int keyboard_poll(void) {
    static int shift = 0, caps = 0, ext = 0;
 
    uint8_t st = inb(KBD_STATUS);
    if (!(st & 0x01)) return -1;            
    uint8_t sc = inb(KBD_DATA);
    if (st & 0x20) return -1;               
 
    if (sc == 0xE0) { ext = 1; return -1; }
    if (ext) {
        ext = 0;
        switch (sc) {
        case 0x4B: return KEY_LEFT;
        case 0x4D: return KEY_RIGHT;
        case 0x48: return KEY_UP;
        case 0x50: return KEY_DOWN;
        case 0x49: return KEY_PGUP;
        case 0x51: return KEY_PGDN;
        case 0x47: return KEY_HOME;
        case 0x4F: return KEY_END;
        }
        return -1;
    }
 
    if (sc & 0x80) {                        
        uint8_t k = sc & 0x7F;
        if (k == 0x2A || k == 0x36) shift = 0;
        return -1;
    }
 
    if (sc == 0x2A || sc == 0x36) { shift = 1; return -1; }
    if (sc == 0x3A)               { caps ^= 1; return -1; }

    /* klaster navigasi (sebagian keyboard tidak mengirim prefix E0) */
    switch (sc) {
    case 0x48: return KEY_UP;
    case 0x50: return KEY_DOWN;
    case 0x49: return KEY_PGUP;
    case 0x51: return KEY_PGDN;
    case 0x47: return KEY_HOME;
    case 0x4F: return KEY_END;
    }

    if (sc >= sizeof(normal))     return -1;
 
    char c = normal[sc];
    int is_letter = (c >= 'a' && c <= 'z');
    if (is_letter) {
        c = (shift ^ caps) ? shifted[sc] : normal[sc];   
    } else if (shift) {
        c = shifted[sc];
    }
    return c ? (int)(uint8_t)c : -1;
}