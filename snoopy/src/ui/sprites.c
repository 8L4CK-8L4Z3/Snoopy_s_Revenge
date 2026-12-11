/* sprites.c - see sprites.h */
#include <string.h>
#include "sprites.h"
#include "cells.h"

const int CELL_W[NSIZES] = { 2, 4, 6, 8 };
const int CELL_H[NSIZES] = { 1, 2, 3, 4 };

typedef struct { const char *r[4]; } Art;

/* the sprites that are really drawn; the others are mirrored copies */
enum { B_BREAK, B_ARROW, B_ARROW_R, B_ARROW_D, B_TRAP, B_HARD, B_BLINK_ON,
       B_BLINK_OFF, B_PUSH, B_SNOOPY, B_BALL, B_BIRD, B_BOOM, B_SNOOPY_PUSH,
       B_CRUMB0, B_CRUMB1, B_CRUMB2,
       B_TOUGH, B_KEY, B_LOCK, B_DOOR, B_DOOR_OPEN, B_PLATE_UP, B_PLATE_DN, B_ICE, B_CRUMBF, B_PIT, B_TELE, B_SBALL, B_PLANE, B_PLANE_V, B_LASER_R, B_LASER_U, B_NEST, B_CLOCK, B_HEART, B_SHIELD, B_COUNT };

/* ART[sprite][size][frame]; an empty second frame repeats the first */
static const Art ART[B_COUNT][NSIZES][2] = {
[B_BREAK] = {
    { {{"%%"}}, {{0}} },
    { {{"#=#=", "=#=#"}}, {{0}} },
    { {{"#=#=#=", "=#=#=#", "#=#=#="}}, {{0}} },
    { {{"#=#=#=#=", "=#=#=#=#", "#=#=#=#=", "=#=#=#=#"}}, {{0}} } },
[B_ARROW] = {
    { {{"<>"}}, {{0}} },
    { {{"[<>]", "[v^]"}}, {{0}} },
    { {{"[ /\\ ]", "[<++>]", "[ \\/ ]"}}, {{0}} },
    { {{"[  /\\  ]", "[<-++->]", "[<-++->]", "[  \\/  ]"}}, {{0}} } },
[B_ARROW_R] = {
    { {{"->"}}, {{0}} },
    { {{"[->]", "[->]"}}, {{0}} },
    { {{"[  \\ ]", "[--->]", "[  / ]"}}, {{0}} },
    { {{"[   \\  ]", "[----->]", "[----->]", "[   /  ]"}}, {{0}} } },
[B_ARROW_D] = {
    { {{"vv"}}, {{0}} },
    { {{"[||]", "[\\/]"}}, {{0}} },
    { {{"[ || ]", "[\\  /]", "[ \\/ ]"}}, {{0}} },
    { {{"[  ||  ]", "[  ||  ]", "[\\    /]", "[ \\--/ ]"}}, {{0}} } },
[B_TRAP] = {
    { {{"XX"}}, {{0}} },
    { {{"/\\/\\", "^^^^"}}, {{0}} },
    { {{"/\\/\\/\\", "|/\\/\\|", "^^^^^^"}}, {{0}} },
    { {{"/\\/\\/\\/\\", "|/\\/\\/\\|", "|^^^^^^|", "^^^^^^^^"}}, {{0}} } },
[B_HARD] = {
    { {{"##"}}, {{0}} },
    { {{"####", "####"}}, {{0}} },
    { {{"######", "#====#", "######"}}, {{0}} },
    { {{"########", "#******#", "#******#", "########"}}, {{0}} } },
[B_BLINK_ON] = {
    { {{"::"}}, {{0}} },
    { {{"|::|", "|::|"}}, {{0}} },
    { {{"+::::+", "|::::|", "+::::+"}}, {{0}} },
    { {{"+::::::+", "|::::::|", "|::::::|", "+::::::+"}}, {{0}} } },
[B_BLINK_OFF] = {
    { {{". "}}, {{0}} },
    { {{". . ", " . ."}}, {{0}} },
    { {{". . . ", " . . .", ". . . "}}, {{0}} },
    { {{". . . . ", " . . . .", ". . . . ", " . . . ."}}, {{0}} } },
[B_PUSH] = {
    { {{"[]"}}, {{0}} },
    { {{"+--+", "|__|"}}, {{0}} },
    { {{"+----+", "| \\/ |", "+----+"}}, {{0}} },
    { {{"+------+", "| \\  / |", "| /  \\ |", "+------+"}}, {{0}} } },
[B_SNOOPY] = {
    { {{":>"}}, {{0}} },
    { {{"(o>)", "d||b"}}, {{0}} },
    { {{" ,--. ", "( o >)", " d||b "}}, {{" ,--. ", "( o >)", " b||d "}} },
    { {{"  ,--.  ", " ( o  >)", "  )__(~ ", " d/  \\b "}},
      {{"  ,--.  ", " ( o  >)", "  )__(~ ", " b\\  /d "}} } },
[B_BALL] = {
    { {{"()"}}, {{"{}"}} },
    { {{"(\\/)", "(/\\)"}}, {{"(/\\)", "(\\/)"}} },
    { {{" .--. ", "( \\/ )", " '--' "}}, {{" .--. ", "( /\\ )", " '--' "}} },
    { {{" .----. ", "/  \\/  \\", "\\  /\\  /", " '----' "}},
      {{" .----. ", "/  /\\  \\", "\\  \\/  /", " '----' "}} } },
[B_BIRD] = {
    { {{"~>"}}, {{"^>"}} },
    { {{"\\o> ", " ^^ "}}, {{"/o> ", " ^^ "}} },
    { {{"\\\\  //", " (o>) ", "  /\\  "}}, {{"  __  ", "-(o>)-", "  /\\  "}} },
    { {{"\\\\    //", " \\(o>)/ ", "  /||\\  ", "  d  b  "}},
      {{"        ", "--(o>)--", "  /||\\  ", "  d  b  "}} } },
[B_BOOM] = {
    { {{"**"}}, {{"++"}} },
    { {{"\\||/", "/||\\"}}, {{"*..*", "*..*"}} },
    { {{"\\ || /", "--**--", "/ || \\"}}, {{"*    *", "  **  ", "*    *"}} },
    { {{"\\  ||  /", " \\ || / ", "---**---", " / || \\ "}},
      {{"*      *", "  *  *  ", "  *  *  ", "*      *"}} } },
[B_SNOOPY_PUSH] = {
    { {{"=>"}}, {{0}} },
    { {{"(o>>", "d/|b"}}, {{"(o>>", "d|/b"}} },
    { {{" ,--. ", "( o >>", " d/\\b "}}, {{" ,--. ", "( o >>", " b/\\d "}} },
    { {{"  ,--.  ", " ( o  >>", "  )__(~~", " d/  \\b "}},
      {{"  ,--.  ", " ( o  >>", "  )__(~~", " b/  \\d "}} } },
[B_CRUMB0] = {                          /* cracks appear */
    { {{"%/"}}, {{0}} },
    { {{"#/#=", "=#\\#"}}, {{0}} },
    { {{"#=/\\#=", "=#\\ /#", "#=#\\#="}}, {{0}} },
    { {{"#=#=/\\#=", "=#=/ \\=#", "#=#\\ /#=", "=#=#\\/=#"}}, {{0}} } },
[B_CRUMB1] = {                          /* the pieces fly apart */
    { {{". ,"}}, {{0}} },
    { {{"'#.,", ",.#'"}}, {{0}} },
    { {{" '#. ,", ".  #' ", " ,'.#,"}}, {{0}} },
    { {{" '#  .,'", ".  #'  #", " ,  '.#,", "'  .,  '"}}, {{0}} } },
[B_CRUMB2] = {                          /* only dust is left */
    { {{". "}}, {{0}} },
    { {{" .  ", ".  ,"}}, {{0}} },
    { {{"  .   ", " .  , ", ".    ."}}, {{0}} },
    { {{"   .    ", " .   ,  ", "  ,   . ", ".      ,"}}, {{0}} } },
[B_TOUGH] = {
    { {{"$$"}}, {{0}} },
    { {{"#&#&", "&#&#"}}, {{0}} },
    { {{"#&#&#&", "&#&#&#", "#&#&#&"}}, {{0}} },
    { {{"#&#&#&#&", "&#&#&#&#", "#&#&#&#&", "&#&#&#&#"}}, {{0}} } },
[B_KEY] = {
    { {{"O="}}, {{0}} },
    { {{"O===", "  ||"}}, {{0}} },
    { {{" .-.  ", "( )===", " `-'||"}}, {{0}} },
    { {{" .--.   ", "(    )==", " `--' ||", "        "}}, {{0}} } },
[B_LOCK] = {
    { {{"{#"}}, {{0}} },
    { {{" ,. ", "[##]"}}, {{0}} },
    { {{" ,--. ", "+-++-+", "|_()_|"}}, {{0}} },
    { {{"  ,--.  ", " /    \\ ", "+------+", "|  []  |"}}, {{0}} } },
[B_DOOR] = {
    { {{"||"}}, {{0}} },
    { {{"|XX|", "|XX|"}}, {{0}} },
    { {{"+====+", "|XXXX|", "+====+"}}, {{0}} },
    { {{"+======+", "|XXXXXX|", "|XXXXXX|", "+======+"}}, {{0}} } },
[B_DOOR_OPEN] = {
    { {{"' "}}, {{0}} },
    { {{"|..|", "|..|"}}, {{0}} },
    { {{"+-..-+", "|    |", "+-..-+"}}, {{0}} },
    { {{"+-....-+", "|      |", "|      |", "+-....-+"}}, {{0}} } },
[B_PLATE_UP] = {
    { {{"__"}}, {{0}} },
    { {{"    ", "[==]"}}, {{0}} },
    { {{"      ", " [==] ", "      "}}, {{0}} },
    { {{"        ", "  [==]  ", "  [==]  ", "        "}}, {{0}} } },
[B_PLATE_DN] = {
    { {{".."}}, {{0}} },
    { {{"    ", "[..]"}}, {{0}} },
    { {{"      ", " [..] ", "      "}}, {{0}} },
    { {{"        ", "  [..]  ", "  [..]  ", "        "}}, {{0}} } },
[B_ICE] = {
    { {{"''"}}, {{0}} },
    { {{"/ / ", " / /"}}, {{" / /", "/ / "}} },
    { {{"/ / / ", " / / /", "/ / / "}}, {{" / / /", "/ / / ", " / / /"}} },
    { {{"/ / / / ", " / / / /", "/ / / / ", " / / / /"}}, {{" / / / /", "/ / / / ", " / / / /", "/ / / / "}} } },
[B_CRUMBF] = {
    { {{";:"}}, {{0}} },
    { {{";:;:", ":;:;"}}, {{0}} },
    { {{";:;:;:", ":;:;:;", ";:;:;:"}}, {{0}} },
    { {{";:;:;:;:", ":;:;:;:;", ";:;:;:;:", ":;:;:;:;"}}, {{0}} } },
[B_PIT] = {
    { {{"\\/"}}, {{0}} },
    { {{"\\__/", " \\/ "}}, {{0}} },
    { {{"\\____/", " \\  / ", "  \\/  "}}, {{0}} },
    { {{"\\______/", " \\    / ", "  \\  /  ", "   \\/   "}}, {{0}} } },
[B_TELE] = {
    { {{"@@"}}, {{"**"}} },
    { {{"/@@\\", "\\@@/"}}, {{"/**\\", "\\**/"}} },
    { {{" /@@\\ ", "(@  @)", " \\@@/ "}}, {{" /**\\ ", "(*  *)", " \\**/ "}} },
    { {{" .@@@@. ", "(@    @)", "(@    @)", " '@@@@' "}}, {{" .****. ", "(*    *)", "(*    *)", " '****' "}} } },
[B_SBALL] = {
    { {{"OO"}}, {{0}} },
    { {{"/OO\\", "\\OO/"}}, {{0}} },
    { {{" .--. ", "(####)", " '--' "}}, {{0}} },
    { {{" .----. ", "(######)", "(######)", " '----' "}}, {{0}} } },
[B_PLANE] = {
    { {{"-+"}}, {{"=+"}} },
    { {{" ,|-", "=[_>"}}, {{" ,|-", "-[_>"}} },
    { {{" _|_  ", "=[o_>>", " `-'  "}}, {{" _|_  ", "-[o_>>", " `-'  "}} },
    { {{" _||_   ", "=[_oo_>>", "  /__\\  ", "   `'   "}}, {{" _||_   ", "-[_oo_>>", "  /__\\  ", "   `'   "}} } },
[B_PLANE_V] = {
    { {{"!v"}}, {{0}} },
    { {{"-||-", " \\/ "}}, {{0}} },
    { {{" _||_ ", "<_()_>", "  \\/  "}}, {{0}} },
    { {{"  _||_  ", " <_||_> ", "  \\||/  ", "   \\/   "}}, {{0}} } },
[B_LASER_R] = {
    { {{"[>"}}, {{0}} },
    { {{"#[=>", "#[=>"}}, {{0}} },
    { {{"####  ", "#[===>", "####  "}}, {{0}} },
    { {{"####    ", "#[=====>", "#[=====>", "####    "}}, {{0}} } },
[B_LASER_U] = {
    { {{"^^"}}, {{0}} },
    { {{" /\\ ", "[##]"}}, {{0}} },
    { {{"  /\\  ", " [||] ", "######"}}, {{0}} },
    { {{"   /\\   ", "  [||]  ", "  [||]  ", "########"}}, {{0}} } },
[B_NEST] = {
    { {{"``"}}, {{0}} },
    { {{" .. ", "(__)"}}, {{0}} },
    { {{" .--. ", "(____)", " '--' "}}, {{0}} },
    { {{" .----. ", "(______)", "(______)", " '----' "}}, {{0}} } },
[B_CLOCK] = {
    { {{"(:"}}, {{0}} },
    { {{".--.", "(:/)"}}, {{"*--*", "(:/)"}} },
    { {{" .--. ", "( :/ )", " '--' "}}, {{"*.--.*", "( :/ )", " '--' "}} },
    { {{" .----. ", "/  |/  \\", "\\  '   /", " '----' "}}, {{"*.----.*", "/  |/  \\", "\\  '   /", " '----' "}} } },
[B_HEART] = {
    { {{"<3"}}, {{0}} },
    { {{"/\\/\\", "\\  /"}}, {{"/\\/\\", " \\/ "}} },
    { {{" _  _ ", "( \\/ )", " '\\/' "}}, {{" _  _ ", "( \\/ )", "  \\/  "}} },
    { {{" .-..-. ", "(  \\/  )", " \\    / ", "  `\\/'  "}}, {{" .-..-. ", "(  \\/  )", "  \\  /  ", "   `'   "}} } },
[B_SHIELD] = {
    { {{"[*"}}, {{0}} },
    { {{"/--\\", "\\**/"}}, {{"/--\\", "\\++/"}} },
    { {{"/----\\", "| ** |", " \\__/ "}}, {{"/----\\", "| ++ |", " \\__/ "}} },
    { {{"/------\\", "|  **  |", " \\    / ", "  \\__/  "}}, {{"/------\\", "|  ++  |", " \\    / ", "  \\__/  "}} } },
};

/* public id -> real sprite, mirrored sideways (fx) and/or upside down (fy) */
static const struct { int base, fx, fy, cl, bevel; } MAP[SP_COUNT] = {
    [SP_BREAK] = { B_BREAK, 0, 0, CL_BREAK, 1 },
    [SP_ARROW] = { B_ARROW, 0, 0, CL_ARROW, 0 },
    [SP_ARROW_R] = { B_ARROW_R, 0, 0, CL_ARROW, 0 },
    [SP_ARROW_L] = { B_ARROW_R, 1, 0, CL_ARROW, 0 },
    [SP_ARROW_U] = { B_ARROW_D, 0, 1, CL_ARROW, 0 },
    [SP_ARROW_D] = { B_ARROW_D, 0, 0, CL_ARROW, 0 },
    [SP_TRAP] = { B_TRAP, 0, 0, CL_TRAP, 0 },
    [SP_HARD] = { B_HARD, 0, 0, CL_WALL, 1 },
    [SP_BLINK_ON] = { B_BLINK_ON, 0, 0, CL_BLINK, 1 },
    [SP_BLINK_OFF] = { B_BLINK_OFF, 0, 0, CL_BLINK, 0 },
    [SP_PUSH] = { B_PUSH, 0, 0, CL_CRATE, 1 },
    [SP_SNOOPY_R] = { B_SNOOPY, 0, 0, CL_HERO, 0 },
    [SP_SNOOPY_L] = { B_SNOOPY, 1, 0, CL_HERO, 0 },
    [SP_BALL] = { B_BALL, 0, 0, CL_BALL, 0 },
    [SP_BIRD] = { B_BIRD, 0, 0, CL_BIRD, 0 },
    [SP_BOOM] = { B_BOOM, 0, 0, CL_BOOM, 0 },
    [SP_SNOOPY_PUSH_R] = { B_SNOOPY_PUSH, 0, 0, CL_HERO, 0 },
    [SP_SNOOPY_PUSH_L] = { B_SNOOPY_PUSH, 1, 0, CL_HERO, 0 },
    [SP_CRUMB0] = { B_CRUMB0, 0, 0, CL_BREAK, 0 },
    [SP_CRUMB1] = { B_CRUMB1, 0, 0, CL_BREAK, 0 },
    [SP_CRUMB2] = { B_CRUMB2, 0, 0, CL_WALL, 0 },
    [SP_TOUGH] = { B_TOUGH, 0, 0, CL_BREAK, 1 },
    [SP_CRACKED] = { B_CRUMB0, 0, 0, CL_BREAK, 1 },
    [SP_KEY] = { B_KEY, 0, 0, CL_BIRD, 0 },
    [SP_LOCK] = { B_LOCK, 0, 0, CL_BIRD, 1 },
    [SP_DOOR] = { B_DOOR, 0, 0, CL_DOOR, 1 },
    [SP_DOOR_OPEN] = { B_DOOR_OPEN, 0, 0, CL_DOOR, 0 },
    [SP_PLATE] = { B_PLATE_UP, 0, 0, CL_DOOR, 0 },
    [SP_PLATE_DN] = { B_PLATE_DN, 0, 0, CL_DOOR, 0 },
    [SP_ICE] = { B_ICE, 0, 0, CL_ICE, 0 },
    [SP_CRUMBF] = { B_CRUMBF, 0, 0, CL_CRATE, 0 },
    [SP_PIT] = { B_PIT, 0, 0, CL_FLOOR, 0 },
    [SP_TELE_A] = { B_TELE, 0, 0, CL_ARROW, 0 },
    [SP_TELE_B] = { B_TELE, 0, 0, CL_BLINK, 0 },
    [SP_TELE_C] = { B_TELE, 0, 0, CL_BIRD, 0 },
    [SP_SBALL] = { B_SBALL, 0, 0, CL_WALL, 0 },
    [SP_PLANE_R] = { B_PLANE, 0, 0, CL_BOOM, 0 },
    [SP_PLANE_L] = { B_PLANE, 1, 0, CL_BOOM, 0 },
    [SP_PLANE_D] = { B_PLANE_V, 0, 0, CL_BOOM, 0 },
    [SP_PLANE_U] = { B_PLANE_V, 0, 1, CL_BOOM, 0 },
    [SP_LASER_R] = { B_LASER_R, 0, 0, CL_TRAP, 0 },
    [SP_LASER_L] = { B_LASER_R, 1, 0, CL_TRAP, 0 },
    [SP_LASER_U] = { B_LASER_U, 0, 0, CL_TRAP, 0 },
    [SP_LASER_D] = { B_LASER_U, 0, 1, CL_TRAP, 0 },
    [SP_NEST] = { B_NEST, 0, 0, CL_BIRD, 0 },
    [SP_MBIRD] = { B_BIRD, 0, 0, CL_BOOM, 0 },
    [SP_CLOCK] = { B_CLOCK, 0, 0, CL_BIRD, 0 },
    [SP_HEART] = { B_HEART, 0, 0, CL_TRAP, 0 },
    [SP_SHIELD] = { B_SHIELD, 0, 0, CL_ARROW, 0 }
};

/* the mirror image of one character */
static char mirror(char c, int fx, int fy)
{
    if (fx) {
        switch (c) {
        case '(': return ')';  case ')': return '(';
        case '[': return ']';  case ']': return '[';
        case '<': return '>';  case '>': return '<';
        case '/': return '\\'; case '\\': return '/';
        case 'd': return 'b';  case 'b': return 'd';
        case ',': return '.';  case '.': return ',';
        }
    }
    if (fy) {
        switch (c) {
        case '/': return '\\'; case '\\': return '/';
        case '^': return 'v';  case 'v': return '^';
        }
    }
    return c;
}

/* Draw sprite id onto screen s at (y, x) with explicit colour class cls.
 * IN s : target screen   y, x : top-left cell   size : 0..3
 *    id : SP_* sprite    frame : animation tick  lv : brightness 0..5
 *    cls : CL_* colour class */
static void draw_sprite_tinted(Screen *s, int y, int x, int size, int id,
                               int frame, int lv, int cls)
{
    const Art *a = &ART[MAP[id].base][size][frame & 1];
    int fx = MAP[id].fx, fy = MAP[id].fy;
    int w = CELL_W[size], h = CELL_H[size], r, c;
    int old = scr_pen(cls);

    if (!a->r[0]) a = &ART[MAP[id].base][size][0];
    for (r = 0; r < h; r++) {
        const char *row = a->r[fy ? h - 1 - r : r];
        int len = row ? (int)strlen(row) : 0;
        for (c = 0; c < w; c++) {
            int sc = fx ? w - 1 - c : c;
            char ch = sc < len ? row[sc] : ' ';
            if (ch != ' ') {
                int l = lv;     /* bevel: lit from the top left (big sizes) */
                if (size >= 2 && MAP[id].bevel) {
                    if (r == 0 || c == 0) l++;
                    else if (r == h - 1 || c == w - 1) l--;
                }
                scr_set(s, y + r, x + c, mirror(ch, fx, fy),
                        l < 0 ? 0 : l > 5 ? 5 : l);
            }
        }
    }
    scr_pen(old);
}

void sprite_draw_cl(Screen *s, int y, int x, int size, int id, int frame,
                    int lv, int cls)
{
    draw_sprite_tinted(s, y, x, size, id, frame, lv, cls);
}

void sprite_draw(Screen *s, int y, int x, int size, int id, int frame, int lv)
{
    draw_sprite_tinted(s, y, x, size, id, frame, lv, MAP[id].cl);
}

int sprite_of_cell(int kind)
{
    switch (kind) {
    case C_BREAK: return SP_BREAK;       case C_ARROW: return SP_ARROW;
    case C_TRAP: return SP_TRAP;         case C_HARD: return SP_HARD;
    case C_BLINK: return SP_BLINK_ON;    case C_CRATE: return SP_PUSH;
    case C_SNOOPY: return SP_SNOOPY_R;   case C_BALL: return SP_BALL;
    case C_BIRD: return SP_BIRD;         case C_TOUGH: return SP_TOUGH;
    case C_CRUMB: return SP_CRUMBF;      case C_PIT: return SP_PIT;
    case C_ICE: return SP_ICE;           case C_KEY: return SP_KEY;
    case C_LOCK: return SP_LOCK;         case C_PLATE: return SP_PLATE;
    case C_DOOR: return SP_DOOR;         case C_IDOOR: return SP_DOOR_OPEN;
    case C_TELE_A: return SP_TELE_A;     case C_TELE_B: return SP_TELE_B;
    case C_TELE_C: return SP_TELE_C;     case C_SBALL: return SP_SBALL;
    case C_PATROL_H: return SP_PLANE_R;  case C_PATROL_V: return SP_PLANE_D;
    case C_LASER_U: return SP_LASER_U;   case C_LASER_R: return SP_LASER_R;
    case C_LASER_D: return SP_LASER_D;   case C_LASER_L: return SP_LASER_L;
    case C_MBIRD: return SP_MBIRD;       case C_MNEST: return SP_NEST;
    case C_CLOCK: return SP_CLOCK;       case C_HEART: return SP_HEART;
    case C_SHIELD: return SP_SHIELD;
    default: return -1;
    }
}
