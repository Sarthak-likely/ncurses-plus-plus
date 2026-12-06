/* ASan/UBSan harness for the extended ncurses++ API (single-file build). */
#define NCURSESPP_IMPLEMENTATION
#include "../ncursespp.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    /* Windows & drawing */
    WINDOW *w = newwin(10, 40, 1, 2);
    waddstr(w, "hello world");
    mvwaddch(w, 1, 5, 'x' | A_BOLD | COLOR_PAIR(2));
    wmove(w, 0, 0);
    waddch(w, 0x4E2D);               /* wide CJK char */
    box(w, 0, 0);
    whline(w, ACS_HLINE, 10);
    wvline(w, ACS_VLINE, 4);
    mvwvline(w, 5, 5, '|', 3);
    mvwhline(w, 6, 6, '-', 5);

    /* Reading back */
    chtype c = mvwinch(w, 1, 5);
    if (!(c & A_BOLD)) return 1;
    chtype chs[64];
    winchstr(w, chs);
    char s[64];
    winnstr(w, s, 16);

    /* Insert/delete */
    winsch(w, '@');
    wdelch(w);
    winsertln(w);
    wdeleteln(w);
    winsdelln(w, 1);
    winsdelln(w, -1);

    /* chgat */
    wmove(w, 0, 0);
    wchgat(w, 5, A_UNDERLINE, 3, NULL);

    /* Colors / attrs */
    start_color();
    init_pair(3, COLOR_RED, COLOR_BLACK);
    init_color(9, 255, 0, 0);
    wattron(w, A_BOLD | A_ITALIC);
    waddstr(w, "styled");
    wattroff(w, A_BOLD | A_ITALIC);
    attr_set(A_BLINK, 2, NULL);
    wattr_get(w, NULL, NULL, NULL);
    wcolor_set(w, 3, NULL);
    wbkgdset(w, ' ' | A_REVERSE | COLOR_PAIR(3));
    wbkgd(w, '.' | COLOR_PAIR(2));
    chtype bg = getbkgd(w);
    (void)bg;

    /* subwindows */
    WINDOW *sub = subwin(w, 4, 10, 2, 2);
    waddstr(sub, "sub");
    WINDOW *der = derwin(w, 3, 5, 0, 0);
    mvwaddstr(der, 0, 0, "der");
    WINDOW *dup = dupwin(w);
    delwin(dup);
    mvderwin(sub, 1, 1);
    mvwin(sub, 2, 3);

    /* scroll regions */
    wsetscrreg(w, 1, 8);
    wscrl(w, 2);
    scroll(w);
    setscrreg(0, 9);

    /* touch */
    touchwin(w);
    touchline(w, 0, 4);
    untouchwin(w);
    is_linetouched(w, 0);
    is_wintouched(w);

    /* overlay / copywin */
    WINDOW *a = newwin(5, 20, 0, 0);
    WINDOW *b = newwin(5, 20, 0, 0);
    waddstr(a, "AAA");
    overlay(a, b);
    overwrite(a, b);
    copywin(a, b, 0, 0, 0, 0, 4, 19, 0);

    /* pads */
    WINDOW *pad = newpad(100, 200);
    for (int i = 0; i < 100; i++)
        mvwprintw(pad, i, 0, "line %d", i);
    pnoutrefresh(pad, 0, 0, 0, 0, 9, 39);
    WINDOW *spad = subpad(pad, 10, 20, 0, 0);
    delwin(spad);
    delwin(pad);

    /* wide char */
    cchar_t cc;
    setcchar(&cc, L"\u4E2D", A_BOLD, 2, NULL);
    WINDOW *ww = newwin(4, 20, 0, 0);
    wadd_wch(ww, &cc);
    waddwstr(ww, L"wide \u4E2D");
    wins_wch(ww, &cc);
    in_wch(&cc);
    winnwstr(ww, NULL, 0); /* not used; skip */
    wchar_t ws[32];
    winwstr(ww, ws);
    cchar_t wc[32];
    win_wchnstr(ww, wc, 8);
    delwin(ww);

    /* border_set / hline_set */
    wborder_set(w, NCURSES_WACS('l'), NCURSES_WACS('m'), NCURSES_WACS('q'),
                NCURSES_WACS('q'), NCURSES_WACS('l'), NCURSES_WACS('k'),
                NCURSES_WACS('m'), NCURSES_WACS('j'));
    whline_set(w, NCURSES_WACS('q'), 8);
    wvline_set(w, NCURSES_WACS('x'), 8);
    box_set(w, NCURSES_WACS('x'), NCURSES_WACS('q'));
    wbkgrndset(w, &cc);
    wgetbkgrnd(w, &cc);

    /* misc */
    keyname(KEY_UP);
    unctrl('A');
    key_name(L'x');
    baudrate();
    erasechar();
    killchar();
    termattrs();
    longname();
    termname();
    napms(1);
    savetty();
    resetty();
    def_prog_mode();
    reset_prog_mode();
    is_cbreak();
    is_echo();
    is_nl();
    is_raw();
    tigetstr("cup");
    tigetnum("lines");
    tparm("\x1b[%i%p1%d;%p2%dH", 3, 5);
    tigetflag("am");
    setupterm("xterm-256color", 1, NULL);
    del_curterm(cur_term);

    delwin(w);
    delwin(sub);
    delwin(der);
    delwin(a);
    delwin(b);
    return 0;
}
