/* ASan/UBSan test for the repaired form library (single-file build). */
#define NCURSESPP_IMPLEMENTATION
#include "ncursespp.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { \
    printf("FAIL: %s (line %d)\n", msg, __LINE__); fails++; } } while (0)

int main(void) {
    /* --- field creation / info --- */
    FIELD *name = new_field(1, 12, 0, 0, 0, 1);
    FIELD *age  = new_field(1, 4,  0, 15, 0, 1);
    FIELD *color = new_field(1, 10, 1, 0, 0, 1);
    FIELD *notes = new_field(3, 20, 1, 15, 0, 1);
    CHECK(name && age && color && notes, "new_field");
    set_field_type(name, TYPE_ALPHA, 1, 12);
    set_field_type(age, TYPE_INTEGER, 0, 0, 150);
    set_field_type(color, TYPE_ENUM, (const char *[]){"red","green","blue",NULL},
                   FALSE, TRUE);
    set_field_type(notes, TYPE_REGEXP, "^[a-zA-Z ]*$");
    set_field_back(name, A_UNDERLINE);
    set_field_pad(color, '_');

    int r, c, fr, fc, nr, nc;
    CHECK(field_info(name, &r, &c, &fr, &fc, &nr, &nc) == E_OK, "field_info");
    CHECK(r == 1 && c == 12 && fr == 0 && fc == 0, "field_info values");

    /* --- buffer round-trip --- */
    CHECK(set_field_buffer(name, 0, "alice") == E_OK, "set_field_buffer");
    CHECK(strcmp(field_buffer(name, 0), "alice") == 0, "field_buffer");

    /* --- form layout / scale --- */
    FIELD *fld[5]; fld[0] = name; fld[1] = age; fld[2] = color;
    fld[3] = notes; fld[4] = NULL;
    FORM *form = new_form(fld);
    CHECK(form != NULL, "new_form");
    CHECK(field_count(form) == 4, "field_count");
    int rows = 0, cols = 0;
    CHECK(scale_form(form, &rows, &cols) == E_OK, "scale_form");
    CHECK(rows >= 4 && cols >= 20, "scale_form size");
    CHECK(rows == 4, "scale_form rows");   /* rows: field at row/ -> 4 */
    CHECK(field_index(name) == 0, "field_index");
    CHECK(current_field(form) == name, "current_field");

    /* --- window attach + post --- */
    WINDOW *win = newwin(rows + 4, cols + 6, 1, 2);
    CHECK(win != NULL, "newwin");
    set_form_win(form, win);
    WINDOW *sub = derwin(win, rows + 2, cols + 2, 1, 1);
    set_form_sub(form, sub);
    CHECK(post_form(form) == E_OK, "post_form");

    /* --- driver: typing into current field --- */
    CHECK(current_field(form) == name, "current field is name");
    for (const char *p = "bob"; *p; p++)
        CHECK(form_driver(form, *p) == E_OK, "form_driver type");
    CHECK(strcmp(field_buffer(name, 0), "bobbob") != 0, "buffer appended");
    /* reset then type */
    set_field_buffer(name, 0, "");
    for (const char *p = "bob"; *p; p++)
        form_driver(form, *p);
    CHECK(strcmp(field_buffer(name, 0), "bob") == 0, "typed value");

    /* --- driver: next field --- */
    CHECK(form_driver(form, REQ_NEXT_FIELD) == E_OK, "next field");
    CHECK(current_field(form) == age, "current field is age");
    set_field_buffer(age, 0, "42");
    CHECK(form_driver(form, REQ_VALIDATION) == E_OK, "age validates");
    set_field_buffer(age, 0, "notanumber");
    CHECK(form_driver(form, REQ_VALIDATION) != E_OK, "age rejects bad");

    /* --- enum choice rotation --- */
    CHECK(form_driver(form, REQ_NEXT_FIELD) == E_OK, "next field 2");
    CHECK(current_field(form) == color, "current field is color");
    CHECK(form_driver(form, REQ_NEXT_CHOICE) == E_OK, "next choice");
    CHECK(strcmp(field_buffer(color, 0), "green") == 0, "enum -> green");
    CHECK(form_driver(form, REQ_NEXT_CHOICE) == E_OK, "next choice 2");
    CHECK(strcmp(field_buffer(color, 0), "blue") == 0, "enum -> blue");

    /* --- validation of regexp field --- */
    CHECK(form_driver(form, REQ_NEXT_FIELD) == E_OK, "next field 3");
    CHECK(current_field(form) == notes, "current field is notes");
    set_field_buffer(notes, 0, "hello world");
    CHECK(form_driver(form, REQ_VALIDATION) == E_OK, "notes validates");
    set_field_buffer(notes, 0, "hello 123");
    CHECK(form_driver(form, REQ_VALIDATION) != E_OK, "notes rejects digits");

    /* --- unpost / free --- */
    CHECK(unpost_form(form) == E_OK, "unpost_form");
    CHECK(post_form(form) == E_OK, "repost");
    CHECK(unpost_form(form) == E_OK, "unpost 2");
    free_form(form);
    delwin(sub);
    delwin(win);
    free_field(name); free_field(age); free_field(color); free_field(notes);

    printf(fails ? "FORM TEST FAILED (%d)\n" : "FORM TEST PASSED\n", fails);
    return fails ? 1 : 0;
}
