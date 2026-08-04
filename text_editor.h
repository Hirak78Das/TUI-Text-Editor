
#include <asm-generic/ioctls.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <termio.h>
#include <termios.h>
#include <unistd.h>

typedef u_int8_t u8;
typedef u_int32_t u32;

typedef struct {
  u8 screen_width;
  u8 screen_height;
  u8 win_offset; // hidden lines count
} Editor_config;

typedef struct {
  u32 row;
  u32 col;
} cursor;

typedef struct {
  u8 *text;       // stores starting address
  u32 length;     // Current number of characters used
  u32 l_capacity; // Total allocated bytes (grows exponentially)
} Line;

typedef struct {
  cursor pos;
  Line *buff;
  u32 buff_index;
  u32 num_lines;
  u32 buff_capacity; // total allocated slots(8 byte each) to store addresses;
  u8 key;
} Editor_State;

void Engine();
void store_key_in_buffer(Editor_State *editor);
void malloc_line(Editor_State *editor, u32 row);
void delete_char_backward(Editor_State *editor);
void join_with_prev_line(Editor_State *ed);
void refresh_line(u32 row, u8 *line, u32 length);
void move_cursor(u32 row, u32 col);
void implement_enter_key(Editor_State *editor);
void enable_raw_mode(struct termios *raw_termios);
void disable_raw_mode(struct termios *orig_termios);
void delete_cur_till_end_screen();
void check_if_buffer_overflowed(Editor_State *editor);
void check_if_text_overflowed(Editor_State *editor, u32 row);
void render_lines(u32 row, u32 end_index, Editor_State *editor);
void delete_line_from_buff(u32 row);
void add_char_in_between_line(Editor_State *editor);
void refresh_char(Editor_State *editor);
void get_window_size();
void implement_escape_sequence(Editor_State *editor);
void implement_arrow_keys(Editor_State *editor, u8 arrow_key);
void cursor_up_scroll(Editor_State *editor);
void cursor_down_scroll(Editor_State *editor);
