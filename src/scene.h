#ifndef MKD_SCENE_H
#define MKD_SCENE_H
#include "native.h"
/* What the game side hands to the renderer: plain numbers, no engine types. */

typedef struct SceneMaterial {
    const unsigned char* pixels;    /* RGBA8, alpha is the gloss map */
    int width, height;
    const unsigned char* before; int before_width, before_height; float still;       /* a mouth of Konquest's people: the picture it had, and how much of that is still seen */
    int speaks, changed;
    float pane[4], paned;           /* where in its picture a window is that light may come through, and how bright the picture is there */
    int grass, upright;             /* ground where tufts may grow; and the tufts themselves, which take light as the ground does */
    int lava;                       /* its picture is lava */
    int soft;                       /* feet leave prints there */
    int burns;                      /* a flame: no lamp shines on it */
    float color[4];                 /* material colour times its diffuse strength */
    float ambient[4];               /* light that reaches it from everywhere */
    float boost;                    /* makes the light that reaches it stronger, up to full */
    float shine[4]; float shine_limit;     /* what scenery takes of it */                 /* highlight colour; w is the sharpness */
    int hidden, two_sided, blended, order, no_inside;          /* no_inside: a see-through piece whose sides that face away are left out */
    float metres;               /* or closer by this length, wherever the fighter stands */
    float nearer;               /* wins over what lies this much closer: a step in 1 / distance */
    int limb;                       /* which of a fighter's 15 limbs it belongs to, or -1 */
    int sampling;                   /* the engine's filter and wrap flags */
    const unsigned char* shadow;    /* scenery: a second picture whose alpha darkens the first */
    int shadow_width, shadow_height, shadow_sampling, shadow_covers;    /* 1: it lies over the first, where its alpha says; 2: it adds light there */
    const unsigned char* mirror;    /* a picture reflected instead of the round highlight, such as ice */
    int mirror_width, mirror_height, iced;     /* iced: all over, not only where the picture is glossy; 2: added to the colours */
    float slide[4];                 /* how far moving textures have scrolled */
    float glare;                    /* HDR: shines by itself, this many times as strong as added light does; flames, lava, weapon trails */
    float eyes[4], gaze[4], around[4];         /* HDR: the part of the picture that eyes are painted on (from u, v to u, v), their colour, how strong, and the part with the skin that they light up */
    int eye_kind;                   /* and how they are painted there, see give_eyes in assets.c */
    int glow;                       /* HDR: a weapon with light around it: 1 more than its kind in weaponglow.c */
    int unlit, full_at_255;         /* scenery: only the colours painted on it (2: and cut at the screen's edge as usual); those have 255 as full strength and not 128 */
} SceneMaterial;

typedef struct SceneLights {
    float dir[2][4], color[2][4];   /* dir points from the light */
    float eye_at[4];                /* direction the camera looks */
    float eye_from[4];              /* where it stands */
    float ambient[4];
    float shine_dir[4], shine_color[4];     /* the light the highlights come from */
    float scenery_shine_dir[4], scenery_shine_color[4];
    float scenery_dir[2][4], scenery_color[2][4];       /* most arenas have none: their light is painted on */
    float scenery_ambient[4], back[4], near_clip, far_clip;
    float point_at[2][4], point_color[2][4];    /* glows from hits and projectiles: w of the place is how far they reach, 0 for none */
    float lamp_at[4], lamp_color[4];        /* a lamp that hangs in the arena and shines on the scenery alone, kept as those are */
    float lantern[128][4], lantern_color[128][4]; int lantern_count, soft, soft_shadows; float evening;      /* evening: 0 to 24 while windows are lit, or -1 */      /* Konquest's lanterns, lamps and fires: place and reach; and their colour at this hour */
    const unsigned char* lava_map; int lava_version; float lava, lava_clock;       /* Konquest's lava from above, see lava.c, whether some is near, and a clock */
    float wet, drops, rain_clock;           /* Konquest's ground after rain: how wet, how much falls now, and a clock for the rings in the puddles */
    float ground, ice;                      /* how high the ground is that mirrors the scene; more than 0: it is ice and not wet, and how much */
    float fog[4], fog_from, fog_to;         /* scenery fades to this colour with distance; w is 1 when it does */
    /* the fighters' shadows: the lamp's right, up and forward, how dark, and the floor they fall on */
    float shadow_axes[3][4], shadow_strength, shadow_floor;
} SceneLights;

typedef struct SceneModel {
    NativeMesh* mesh;
    SceneMaterial* materials;
    int material_count;
    float (*bones)[4][4];           /* model space, column vectors */
    int bone_count;
    float world[4][4];
    /* scenery only: how the game asked for it to be drawn */
    int fades, scenery, hidden, put_away, two_sided, order, over_sprites, no_depth_test, no_depth_write;
    unsigned int unseen;            /* a bit for each share of the screen that does not show it */
    unsigned int piece;             /* scenery of Motor Kombat: 1 more than the number of the piece that it belongs to; 0: not looked up yet */
    int faces;                      /* it is turned to the camera, so once more for each share of the screen */
    int sky;                        /* the backdrop: neither fog nor the arena's light reaches it. 2: further than the camera sees, and still drawn. 3: the fog reaches it */
    float cutoff;                   /* scenery: dots fainter than this are left out */
    int edges;                      /* scenery: soft edges of cut-out pictures hide nothing. 2: those of thin leaves too */
    int blend_from, blend_to;       /* the engine's blend codes; 0 means the usual mix */
    float depth_bias;
    int turn;                       /* scenery: so many places later in the list where the distance is the same */
    int painted;                    /* a fighter's, but with light painted on it, as scenery has */
    int grass;                      /* some of it is such ground */
    int lava;                       /* some of it is lava */
    int smoke; float smoke_at[3];   /* smoke rises from there: 1 more than its kind in air.c */
    int chest;                      /* 1 a common chest, 2 a golden one */
    int plant; float crown_at[3], crown_wide, crown_high;       /* a tree or bush: 1 more than its kind in air.c, the lowest and middle point of its leaves, and how far they go */
    int lantern; float lantern_at[3];       /* one hangs, stands or burns in it, there: 1 more than its kind */
    int copy_count;                 /* more than 0: drawn once at each of these places instead of at world */
    float (*copies)[4][4];
    float limb_worlds[15][4][4];    /* where the limbs that came off are */
    unsigned int limbs_off;         /* one bit for each */
    float feet[3];                  /* of whom it is the shadow */
    int flat_shadow;                /* not seen itself: one of Konquest's people pressed flat, to darken the ground */
    int casts_shadow;               /* on the floor, from around the model's own place */
    float low[3], high[3]; int measured;    /* how far it reaches, once somebody asked */
    unsigned meets; float aside; int aside_until;   /* it stands before the fighters: 1 while it is see-through for that */
    float opening[4], seen_from[4]; /* seen only through an opening in a wall: from x, to x, the wall's z, 1 if so; and the camera's place */
    float burn[4];                  /* a fighter whom fire eats away: how far it has come, 0 to 1, and from where on the body */
    int glowed_on;                  /* the scene's point lights reach it */
    SceneLights *lights, *usual_lights;     /* boned models with their own lamp; 0 means the scene's */
} SceneModel;


/* sprites.c: flat pictures, particles and text, in the order they were asked for */
typedef struct SpriteVertex { float pos[3], uv[2]; unsigned char color[4]; float box[4]; /* the part of the picture to stay in */ } SpriteVertex;
typedef struct SpriteBatch {
    int first, quads;
    const unsigned char* pixels;    /* 0 is plain white */
    int width, height, sampling, blend_from, blend_to;
} SpriteBatch;
typedef struct SpriteList { SpriteVertex* corners; int quad_count, quad_room; SpriteBatch* batches; int batch_count, batch_room; } SpriteList;
enum { SPRITE_LISTS = 5, SHARED_LISTS = SPRITE_LISTS, ALL_LISTS = SPRITE_LISTS + 3 };       /* from SHARED_LISTS on: list 0 for the second share of the screen and the others */
void sprites_share(int which);      /* what is asked for list 0 goes to this share's */
SpriteList* sprites(int which);    /* 0: in the scene, in its own space; 1: over the picture, 0 to 1 from the top left; the same for Puzzle Kombat: 2: its place, behind the scene, 3: its boards, 4: its pieces */
int boards_in_front(void);         /* 3 and 4 go over the scene and not behind it */
void sprites_clear(int which);
void sprite_pixels(int which, const unsigned char* pixels, int width, int height, int sampling, int from, int to, const SpriteVertex corners[4]);     /* from the bottom left round to the bottom right; pixels 0: plain */
void sprites_gather(void);

/* grass.c: tufts on Konquest's lawns */
int grass_ground(const char* picture);
/* chests.c: light in Konquest's chests */
int chest_kind(const char* picture);     /* 1 a common one, 2 a golden one */
void chests_begin(void); void chests_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3]);
void grass_begin(void);
void grass_add(const SceneModel* m, const float right[3], const float up[3], const float at[3], const float pos[3]);
void grass_end(const float eye[3]);
SceneModel* grass_model(void);

/* air.c: leaves, fireflies and embers in Konquest */
int air_plant(const char* picture);
int lava_picture(const char* name);
void lava_begin(void), lava_end(SceneLights* s);
void lava_piece(const SceneModel* m, const float right[3], const float up[3], const float at[3], const float pos[3]);
int step_ground(const char* picture);
void steps_settle(void);
void steps_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3], float passed, float day);
int grass_ground_at(float at[3], float up[3], float color[3], int* under);
int grass_places(float (*out)[3], int most, float x, float z, float reach, float apart);
void birds_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3], float passed, float day, float night);
float lava_near(const float at[3], float from[3]);
int lava_seen(const float eye[3], const float ahead[3], const float right[3], const float up[3]);
int lava_reaches(float x0, float z0, float x1, float z1);
void air_begin(const SceneLights* s);
int air_smokes(const char* picture, float wide, float deep);
void air_smoke(int kind, const float at[3], const float eye[3]);
void air_source(int kind, const float at[3], float wide, float high, const float eye[3]);
void air_draw(const float right[3], const float up[3], const float eye[3], const float ahead[3]);
void sprites_behind(void);
void screen_shape(float wide_over_high);
enum { TOUCH_MENU, TOUCH_FIGHT, TOUCH_PUZZLE, TOUCH_KONQUEST, TOUCH_CHESS, TOUCH_TALK, TOUCH_WATCH, TOUCH_MIGHT, TOUCH_SIGHT, TOUCH_MOTOR };      /* TALK, WATCH: somebody speaks, a finishing move is shown */
int flow_minigame(void);                            /* 1 Test Your Might, 2 Test Your Sight */
int konquest_display(void);                  /* fight.c: the compass and the calendar are shown */
int touch_layout(void);                     /* fight.c: what buttons there are to touch now */
enum { MOTOR_AWAY, MOTOR_FLIES, MOTOR_DRIVES, MOTOR_OVER };     /* no race; the camera's flight before it, which any button ends; the race; it is over */
int motor_running(void), motor_stage(void), motor_by_touch(void), motor_tilting(void), motor_gas_itself(void);     /* flow.c, motorgame.c */
int native_portrait(int set);               /* main.c: PORTRAIT MODE, the game also plays on a phone held upright; below 0 only asks */
int by_touch(void);                        /* main.c: the options for playing by touch are there */
int fight_dpad(void);                      /* pauseoptions.c: in fights, 0 for the stick, 1 for a D-pad in its place, 2 for both */
void fight_choose_dpad(int how);
/* touch.c: the page to arrange the buttons of a fight, which controls.c shows. */
void touch_arrange(int on), touch_usual_places(void), touch_set_both(int on);
int touch_place_size(int step), touch_place_one(void), touch_both(void);
int touch_skips(void);                      /* in a talk: the main button ends it now */
int weapon_near(void);                      /* player 1 stands by a weapon that can be picked up */
void screen_touch(int on);                  /* there are buttons to touch in the lower corners */
void menus_fill(int on);

/* cursor.c: the mouse pointer */
void cursor_part(const NativeMesh* mesh, const SceneMaterial* materials, int count);
void cursor_make(void);
void cursor_show(void);

/* game side (stage.c) */
void stage_pointer(const char* file);       /* the model of the mouse pointer; it stays in the game's memory */
int stage_start(const char* file, const char* stance, int palette);
void stage_step(float frames);      /* 60ths of a second */
void stage_pose(float animation_frame);
void stage_place(int which, const float world[4][4]);
void stage_look_at(const float at[3]);
void stage_play(int loops, float frame, float other);
int stage_dump(int which, const char* file);
#define STAGE_FIGHTERS 4
SceneModel* stage_model(int which);
void stage_head(int which, float at[3]);
SceneLights* stage_lights(void);

int engine_start(void);             /* assets.c; once, before anything is loaded */

/* fight.c: the game's own fighting code; look is 0 to 3: costume times two, plus one for the other colours */
enum { PAD_ITEM = 1, PAD_BLOCK = 2, PAD_STYLE = 4, PAD_THROW = 8, PAD_2 = 0x10, PAD_4 = 0x20, PAD_3 = 0x40, PAD_1 = 0x80, PAD_SELECT = 0x100,        /* only on the fighters of a character select */
       PAD_START = 0x800, PAD_UP = 0x1000, PAD_RIGHT = 0x2000, PAD_DOWN = 0x4000, PAD_LEFT = 0x8000,
       PAD_LOOK_LEFT = 0x10000, PAD_LOOK_RIGHT = 0x20000, PAD_LOOK_UP = 0x40000, PAD_LOOK_DOWN = 0x80000 };      /* the last four for Konquest's camera, where there is no second stick */
void fight_sticks(int pad, const float left[2], const float right[2]);     /* -1 to 1, right and down */
void fight_prepare(unsigned int seed);           /* before the arena */
void fight_walls(void);
int fight_start(const char* first, const char* second, int first_look, int second_look, int practice, int computer);   /* computer: 1 for the first fighter, 2 for the second, 3 for both */
void fight_buttons(int pad, unsigned int buttons);
int flow_practice(void);            /* a practice fight, and nothing else about to come up */
int practice_can_reset(void);
int practice_sides(void);           /* there are two sides to choose from */
int practice_side(void);            /* 1: the player moves the opponent now */
void practice_choose_side(int which);       /* as soon as the fight goes on */
void practice_side_back(void);      /* before the fight ends */
void practice_step(unsigned int held[2]);
int training_shown(void); void training_draw(void);     /* practice.c: the list of fatality training */
void fight_new_screen(void);
void fight_step(void);              /* a 60th of a second */
void fight_report(int tick);
void fight_middle(float at[3], float* apart);
void fight_look(void);
void fight_camera(float eye[4][4], float window[2]);

const char* fighter_name(int number);

/* flow.c: the game's screens */
void filter_turn(void);             /* the texture filter on or off */
void flow_start(int with);          /* 0 from the game's own beginning, 1 the main menu, 2 one player's select screen, 3 two players', 4 the credits */
int flow_together(void); float flow_shape(void);         /* a menu's width for its height; 0: it fills the window */
enum { PLACE_MENU, PLACE_TITLE, PLACE_KRYPT, PLACE_CHESS, PLACE_KONQUEST, PLACE_FIGHT };
int flow_at_lobby(void);                    /* the page behind MK ONLINE is shown */
int flow_place(void), flow_only_fights(void);
int pad_light(int player, unsigned char colour[3]);      /* padlight.c */
void waypoint_colour(unsigned char colour[3]);           /* of the realm he is in */
int flow_is_puzzle(void);           /* Puzzle Kombat is running */
int flow_changed(void);             /* true once after a new screen, or a rematch, began */
int match_again(void);
/* shortcut.c: straight to one part of the game */
int shortcut_take(const char* name);         /* "chess" or "mkdeception://chess"; 0: there is no such part */
int shortcut_step(int place, int at_menu);
unsigned int shortcut_buttons(void);
int menu_running(void);             /* one of the game's flat screens and not a fight or the tower */
enum { SECOND_NONE, SECOND_MAY, SECOND_WAITS, SECOND_HERE };
int flow_owned(void);               /* each device belongs to one player: 1 yes, 0 no, -1 as before */
int flow_second(void);              /* the second player: cannot join, may by pressing Start, is waited for, or plays */
/* Motor Kombat's players, on its select screen and in the race (motormenu.cpp). */
int motor_second(void);              /* as flow_second, or -1 elsewhere */
int motor_seats(void);               /* the third and the fourth: bits 2 and 3 */
int motor_seat_open(void);           /* which of these may join now by pressing Start, or -1 */
void motor_seats_draw(void);
int motor_paused_by(void);           /* whose presses its pause menu gets as well */
int flow_signs_for(void);           /* whose buttons the screen shows */
int fight_paused(void);             /* the pause menu is open, for a player at this computer */
int fight_still(void);              /* and everything waits for it; online a fight goes on */
int menu_elsewhere(void);           /* it is only the other player's */
int fight_person(void);             /* the first side that a person plays, or -1 */

/* pointer.cpp: the mouse and the Apple TV's remote in the menus */
typedef struct Pointer {
    float x, y;             /* in the picture, 0 to 1 from the top left */
    int moved;              /* since the last step */
    int choose, back;       /* its buttons: 1 held, 2 pressed since the last step, however briefly */
    int wheel;              /* notches up since the last step */
    int finger;             /* it is one on a screen: it cannot show what it is on before it takes that, so a fighter is chosen first and taken with a second tap */
} Pointer;
typedef struct Remote { float x, y; int click, back, start; unsigned int ring; } Remote;     /* the finger's place, -1 to 1 with down positive */
unsigned int remote_step(const Remote* r);      /* the same for the Apple TV's remote, in the menus */
unsigned int pointer_back(void);
unsigned int pointer_usual_back(void);          /* the same on most screens; it differs by the disc */
unsigned int pointer_main(void);                /* the button that goes on from here: Start where nothing else does */
unsigned int pointer_step(const Pointer* p);     /* before each fight_step: what to press on the controller of the person in the menus */
void pointer_ticks_online(void);     /* before each tick of an online match, where pointer_step comes once a picture */
int pointer_pad(void);              /* whose controller that is */
int pointer_wanted(void);           /* there is something to point at now */
int pointer_page(float* x, float* y, int* click, int* back);     /* for a page of our own, in the menus' 640 by 480: whether it moved, and a click or a step back since this was last asked */
int pointer_at(float* x, float* y); /* its place in the picture; whether it moved or was clicked since this was last asked */
void native_asks(int how);          /* each step by a part of the game that waits for a button: 0 any click is the main button, 1 walking in the Krypt, 2 only its signs, 3 as 0, and going back means nothing */
int pointer_no_back(void);          /* that 3 */
int chess_goes_back(void);          /* fight.c: a chosen piece or spell can be put back */
int pointer_wants_back(void);       /* there is a way back from here, and nothing on the screen to tap for it */
int pointer_on_portraits(void);     /* the player is choosing a fighter: 1, or 2 with other outfits to choose from, and 4 more if there is a second version of this one; 8 more: for the right side */
void native_button(int x, int y, int w, int h, int id);     /* and where its signs are, from the bottom of the screen, with the button's number */
void native_board_place(int place); /* by the same, before that: where the click would go, as a number for online_point, or -1 */
void native_board(int button);      /* by the chess board, which moves its own cursor: the button a click there is, or 0 */
int view_point(const float at[3], float* x, float* y);      /* where a place in the arena is in the picture, 0 to 1; 0 if it is behind */
int pointer_wraps(int direction);   /* a step that way (PAD_UP, PAD_DOWN...) would go round to the list's other end */

/* arena.c */
int arena_load(const char* file, SceneLights* lights);
void arena_none(SceneLights* lights, float light);      /* for menus */
void arena_konquest(SceneLights* lights);
void arena_camera(const float eye[4][4]);
void arena_faces(const float at[3]);     /* flames and particles turn to somebody who looks that way */
void arena_update(const float eye[4][4]);
void arena_state(void);
SceneModel* arena_parts(int* count);

/* renderer.c */
/* Several players' views on one screen: each its own part of the picture (from the left and the top, 0 to 1), its own eye and the particles that turn to
   that. Everything else is the same models. With no shares, renderer_draw draws one view on all of it. */
enum { SHARES = 4 };
typedef struct Share { float x, y, w, h, view_projection[4][4], eye_at[4], eye_from[4]; } Share;
void renderer_shares(const Share* shares, int count);      /* until the next call */
int renderer_start(int width, int height, int show_window);
/* motorgame.c */
int motor_shares(void);                             /* how many players share the screen now; 0: one has all of it */
const float* motor_place_of(int view);              /* which part of it is whose: from the left and the top, width and height, 0 to 1 */
void motor_look_from(int view);                     /* the game's camera is that player's */

/* a list of models: fighters and scenery */
void renderer_draw(SceneModel** models, int count, SceneLights* lights, const float view_projection[4][4]);
void renderer_forget(void);          /* every picture and model is sent again when it is next drawn */
void renderer_unlink(void);          /* before snapshot_take() in a fight: no model says where it was sent to, so that none is wrong about it later */
void renderer_put_back(void);        /* after snapshot_restore() of that: only what is different now is sent again */
void renderer_went_back(void);       /* after rewind_back(): what may be another picture or model now is sent again */
void renderer_changed(const unsigned char* pixels);     /* a picture that was drawn before is not as it was */
void renderer_picture_gone(const void* pixels);          /* before its memory is given back */
int renderer_save(const char* path);
void renderer_light(void);           /* before the start: edges and slanted ground less smooth, for an old iPhone */
void renderer_filter(int on);           /* the textures twice as fine, or as they are; at any time */
void renderer_say(const char* words);
int renderer_knows_room(void);      /* whether the screen says how much brighter than white it gets; hdr_room() is what the player says */
int renderer_bright(void);          /* HDR is on, and the screen has it */
void renderer_hdr_square(float level);      /* the setup's square of this brightness in the brightest white; 0: none */
int renderer_glows(void);           /* whether the picture has HDR now */
int weapon_glow(const char* picture); void weapon_glows_draw(const float eye[3]);      /* weaponglow.c */
float hdr_room(void), hdr_glow(void);       /* hdrsetup.c */
void hdr_setup_open(void), hdr_setup_draw(void), native_menu_layer(int on);
unsigned int hdr_setup(unsigned int held);
void controls_open(int in_game), controls_gone(void), controls_draw(void);      /* controls.c: the page that says what each button does */
int controls_shown(void), controls_hides(const char* picture);
unsigned int controls_step(unsigned int held);
void page_sign(const unsigned char* picture, float x, float y, float size);      /* its middle, in the 640 by 480 of the menus */
void page_shade(float l, float t, float r, float b, int solid);
float page_words(const char* text, float x, float y, float size, int side, int shade);    /* side: 0 begins at x, 1 around x, 2 ends at x; gives the width */
unsigned int pointer_outfit_button(void);       /* changes the outfit on the character select */
int pointer_on_fighters(int user);              /* this player's cursor is on the fighters there */
const char* pointer_select_page(void);          /* the open page if fighters are chosen there, else 0 */
unsigned int pointer_select_does(int user);     /* PAD_ bits that do something for player 1 or 2 there now */
int pointer_can_turn(int user);                 /* the same, also when Chess Kombat's teams are chosen: SELECT turns some portraits */
void pause_options(unsigned int held[2]), pause_options_draw(void);         /* pauseoptions.c */
int pause_options_up(void);
float pause_options_right(void);   /* where its window ends, on the menus' 640 */
unsigned int pause_options_point(const Pointer* p);
void quests_step(unsigned int held[2]), quests_draw(void);     /* quests.c */
int quests_up(void);
unsigned int quests_point(const Pointer* p);
int challenge_up(void);     /* challenge.c */
unsigned int challenge_point(const Pointer* p);
int lessons_up(void);     /* lessons.c */
unsigned int lessons_point(const Pointer* p);
int trader_up(void);     /* trader.c */
unsigned int trader_point(const Pointer* p);
void renderer_hdr(float strength);     /* light brighter than white where the screen has room for it; 0: none */
void renderer_deep_blacks(int on);     /* leave out the PS2's slightly lighter picture */
void renderer_meter(int on);         /* how many pictures a second, in a corner */
void renderer_crt(float strength);     /* the shades, colours and glow of a television with a tube: 0 for none, 1 for all of it */
double renderer_gpu_ms(int frames, SceneModel** models, int count, SceneLights* lights, const float view_projection[4][4]);
int renderer_width(void);
void renderer_narrow(float widest, int exact);     /* exact: a narrower window shows it with bars above and below; a wider window shows the picture in its middle, this wide for its height; 0: all of it */
float renderer_shape(void);
int renderer_is_upright(void);                          /* a phone held upright: the picture is at the top of its screen */
float renderer_taller(void);                            /* how much more in height than the original's 4:3 the camera then sees, else 1 */
void renderer_resize(float shape);                       /* width over height */
void renderer_part(float part);                         /* so much of the lines asked for, at the same shape */
unsigned int arena_place(void);                         /* a number for the arena that was loaded last */
void ease_step(unsigned int place, float picture_ms, float ours_ms);
void device_too_slow(void);         /* even so: the next start gets the plainer picture, where devices are not known by name (main.c) */
void renderer_follow_window(void);
int renderer_can_vulkan(void), renderer_vulkan(void);      /* only on Windows: whether the game starts with Vulkan */
const char* renderer_vulkan_line(void);      /* the option's name, which also says when it only counts from the next start on: always the same place, with other words in it */
void renderer_choose_vulkan(int on);      /* below 0: as the game thinks best */
int renderer_can_whole(void), renderer_is_whole(void);      /* full screen, where there is a window */
void renderer_whole(int on);
float screen_laid_for(void);                            /* sprites.c: the shape the game placed its flat things for */
void renderer_point(float* x, float* y);     /* from a place in the window to one in the picture, both 0 to 1 */
int renderer_height(void);
void renderer_stop(void);
extern int spear_breaks;             /* src/spear.c */
#endif
