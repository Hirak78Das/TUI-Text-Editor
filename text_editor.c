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
Editor_config editor_conf;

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

void get_window_size() {
  struct winsize win_size;

  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &win_size) == 0) {
    editor_conf.screen_width = win_size.ws_row;
    editor_conf.screen_height = win_size.ws_col;

    // set lines hidden = 0
    editor_conf.win_offset = 0;
  } else {
    perror("ioctl error\n");
  }
}

int main() {
  get_window_size();
  struct termios orig_termios;
  struct termios raw_termios;

  // get the default terminal configuration
  tcgetattr(STDIN_FILENO, &orig_termios);

  // you can modify raw_termios now
  raw_termios = orig_termios;

  // STDIN_FILENO is a file descriptor(data pipe), that simply tells os
  // from where to read the input
  // STDIN_FILENO = 0 --> to read from keyboard

  enable_raw_mode(&raw_termios);

  // enable alternate buffer
  write(STDOUT_FILENO, "\x1b[?1049h", 8);
  // Clear screen and home the cursor before entering your main loop
  // write(STDOUT_FILENO, "\x1b[2J", 4);
  write(STDOUT_FILENO, "\x1b[H", 3);

  Engine();

  // always restore the original terminal state before
  // exiting
  disable_raw_mode(&orig_termios);

  // disable alternate buffer
  write(STDOUT_FILENO, "\x1b[?1049l", 8);

  return 0;
}

void Engine() {

  Editor_State editor;

  editor.pos.row = 0;
  editor.pos.col = 0;
  editor.buff_capacity = 8;
  editor.buff_index = 0;
  editor.num_lines = 1;

  editor.buff = (Line *)malloc(editor.buff_capacity * sizeof(Line));

  if (editor.buff == NULL) {
    printf("memory allocation fail suiii\n");
    return;
  }

  malloc_line(&editor, editor.pos.row);

  if (editor.buff->text == NULL) {
    printf("memory allocation fail\n");
    return;
  }

  while (1) {
    read(STDIN_FILENO, &editor.key, 1);

    // ctrl q/Q -> quit
    if (editor.key == 17) {
      break;
    }

    // escape sequence --> dont store in buffer
    if (editor.key == 27) {
      implement_escape_sequence(&editor);
      continue;
    }

    // implement backspace
    if (editor.key == 127) {

      if (editor.pos.col == 0 && editor.pos.row == 0) {
        continue;
      }
      if (editor.pos.col != 0) {
        delete_char_backward(&editor);
        continue;
      }
      if (editor.pos.col == 0 && editor.pos.row != 0) {
        join_with_prev_line(&editor);
        continue;
      }
    }

    // add char in between a line
    if (editor.pos.col < editor.buff[editor.pos.row].length - 1 &&
        editor.key != '\n') {
      add_char_in_between_line(&editor);
      continue;
    }

    check_if_buffer_overflowed(&editor);

    // enter key
    if (editor.key == '\n') {
      implement_enter_key(&editor);
      continue;
    }

    check_if_text_overflowed(&editor, editor.pos.row);

    store_key_in_buffer(&editor);
  }

  // free the memory
  free(editor.buff);
  editor.buff = NULL;
  return;
}

void add_char_in_between_line(Editor_State *editor) {
  u32 *row = &editor->pos.row;
  u32 *col = &editor->pos.col;
  u32 *length = &editor->buff[*row].length;

  check_if_text_overflowed(editor, *row);

  u32 size = *length - *col;
  memmove(&editor->buff[*row].text[*col + 1], &editor->buff[*row].text[*col],
          size);
  editor->buff[*row].text[*col] = editor->key;

  refresh_line(*row, editor->buff[*row].text, ++*length);
  move_cursor(*row - editor_conf.win_offset, ++*col);
}

void malloc_line(Editor_State *editor, u32 row) {

  editor->buff[row].l_capacity = 16; // last char = \0
  editor->buff[row].text =
      (u8 *)malloc(editor->buff[row].l_capacity * sizeof(u8));
  editor->buff[row].length = 1;
}

void store_key_in_buffer(Editor_State *editor) {
  u32 row = editor->pos.row;
  u32 *col = &editor->pos.col;
  // store the char to the buffer
  editor->buff[row].text[editor->buff[row].length - 1] = editor->key;

  move_cursor(row - editor_conf.win_offset, *col);

  // write char to the screen asap
  write(STDOUT_FILENO, &editor->key, 1);
  editor->buff[row].length++;
  move_cursor(row - editor_conf.win_offset, ++*col);
}

void delete_char_backward(Editor_State *editor) {
  u32 *row = &editor->pos.row;
  u32 *col = &editor->pos.col;

  // if (editor->buff[*row].text == NULL) { // i.e last line
  u32 *len_line = &editor->buff[*row].length;
  for (u8 cursor = *col; cursor <= *len_line - 1; cursor++) {

    if (cursor == *len_line - 1) {
      editor->buff[*row].text[cursor - 1] = '\0';
      break;
    } else {
      editor->buff[*row].text[cursor - 1] = editor->buff[*row].text[cursor];
    }
  }
  (*len_line)--;
  refresh_line(*row, editor->buff[*row].text, *len_line);

  (*col)--;
  move_cursor(*row - editor_conf.win_offset, *col);
  return;
}

void join_with_prev_line(Editor_State *editor) {

  u32 *row = &editor->pos.row;
  u32 *col = &editor->pos.col;
  u32 *buff_index = &editor->buff_index;
  u32 *prev_line_length = &editor->buff[*row - 1].length;
  u32 *prev_line_capacity = &editor->buff[*row - 1].l_capacity;

  *col = *prev_line_length - 1;

  u8 read_bytes = editor->buff[*row].length;

  // before copying handle line overflow
  if (*prev_line_capacity < (*prev_line_length + *col)) {
    *prev_line_capacity *= 2;
    u8 *temp = realloc(editor->buff[*row - 1].text, *prev_line_capacity);
  }

  // copy curr row to prev line
  memcpy(&editor->buff[*row - 1].text[*prev_line_length - 1],
         editor->buff[*row].text, read_bytes);
  *prev_line_length += read_bytes - 1;

  refresh_line(*row - 1, editor->buff[*row - 1].text, *prev_line_length);

  u32 no_of_lines = *buff_index - *row;
  read_bytes = no_of_lines * sizeof(Line);
  memmove(editor->buff + *row, editor->buff + *row + 1, read_bytes);

  delete_line_from_buff(*buff_index);
  render_lines(*row, no_of_lines + (*row - 1), editor);

  malloc_line(editor, *buff_index);
  --*buff_index;
  editor->num_lines--;
  move_cursor(--*row - editor_conf.win_offset, *col);
}

void render_lines(u32 row, u32 end_index, Editor_State *editor) {

  u8 delete_row = row;
  // write the updated lines

  // make cursor invisible-> it might flicker
  write(STDOUT_FILENO, "\x1B[?25l", 6);

  for (u8 start_index = row; start_index <= end_index; start_index++) {

    move_cursor(delete_row - editor_conf.win_offset, 0);

    // delete the chars in the line
    write(STDOUT_FILENO, "\x1B[2K\r", 5);

    write(STDOUT_FILENO, editor->buff[start_index].text,
          strlen((char *)editor->buff[start_index].text));
    delete_row++;
  }
  // make cursor visible-
  write(STDOUT_FILENO, "\x1B[?25h", 6);
}

void delete_line_from_buff(u32 row) {
  u8 buff[] = "\x1B[2K";
  u8 len_buff = strlen((char *)buff);
  move_cursor(row - editor_conf.win_offset, 0);

  write(STDOUT_FILENO, "\x1B[2K", len_buff);
}

void refresh_line(u32 row, u8 *line, u32 length) {
  u8 buff[] = "\x1B[2K";
  u8 len_buff = strlen((char *)buff);
  move_cursor(row - editor_conf.win_offset, 0);

  write(STDOUT_FILENO, "\x1B[2K", len_buff);

  write(STDOUT_FILENO, line, length);
}

void refresh_char(Editor_State *editor) {
  u32 row = editor->pos.row;
  u32 col = editor->pos.col;

  move_cursor(row - editor_conf.win_offset, col);
  write(STDOUT_FILENO, &editor->buff[row].text[col], 1);
}

void move_cursor(u32 row, u32 col) {
  // to convert rows and col to string use buffer
  char buf[16]; // escape sequence takes max 11 byte
  // snprintf formats the string and calculates the exact byte length
  u8 len_sequence = snprintf(buf, sizeof(buf), "\x1b[%d;%df", ++row, ++col);
  write(STDOUT_FILENO, buf, len_sequence);
}

void implement_arrow_keys(Editor_State *editor, u8 arrow_key) {

  u32 *row = &editor->pos.row;
  u32 *col = &editor->pos.col;
  u32 buff_index = editor->buff_index;
  u32 length_of_last_line = editor->buff[buff_index].length;

  if (arrow_key == 'B') { // down arrow
    // if cursor not in last line
    if (buff_index != *row) {
      // move cursor one line down
      ++*row;
      if (*row - editor_conf.win_offset == editor_conf.screen_width) {
        printf(" :%d%d \n", *row + 1, editor_conf.screen_width);
        cursor_down_scroll(editor);
      }

      if (*row == buff_index) {
        // if empty line or prev line>curr line
        if (length_of_last_line == 1 || length_of_last_line - 1 < *col) {
          *col = length_of_last_line - 1;
        }
      } else {
        u32 next_line_length = editor->buff[*row].length;
        if (*col > next_line_length - 1) {
          *col = next_line_length - 1;
        }
      }
    }
  } else if (arrow_key == 'A') { // up arrow
    if (*row != 0) {

      if (editor_conf.win_offset == *row) {
        cursor_up_scroll(editor);
      }
      --*row;
      u8 prev_line_length = editor->buff[*row].length - 1;
      if (*col >= prev_line_length) {
        *col = prev_line_length;
      }
    }
  } else if (arrow_key == 'D') { // left arrow
    if (*col != 0) {
      *col -= 1;
    }
  } else if (arrow_key == 'C') { // right arrow
    if (*col < editor->buff[*row].length - 1) {
      *col += 1;
    }
  } else {
    return;
  }
  return;
}

void implement_enter_key(Editor_State *editor) {
  u32 *row = &editor->pos.row;
  u32 *col = &editor->pos.col;
  u32 *buff_index = &editor->buff_index;
  // if last or first line in buff and cursor at the end of that line
  if (*row == *buff_index && *col == editor->buff[*row].length - 1) {
    malloc_line(editor, ++*buff_index);
  }
  // if not last line
  else {

    u32 no_of_lines = ++*buff_index - *row;
    u32 size_in_bytes = no_of_lines * sizeof(Line);

    // if last line in buffer, check -->
    check_if_buffer_overflowed(editor);

    // 1. Shift the structs right.
    // At this exact moment, *row + 1 and *row + 2 share the same text pointer.
    memmove(editor->buff + (*row + 2), editor->buff + (*row + 1),
            size_in_bytes);

    // Give *row + 1 different pointer
    malloc_line(editor, *row + 1);

    // if cursor in between chars of the line
    if (*col != editor->buff[*row].length - 1) {
      // print the text after cursor in next line
      size_in_bytes = editor->buff[*row].length - *col;
      memcpy(editor->buff[*row + 1].text, &editor->buff[*row].text[*col],
             size_in_bytes);
      editor->buff[*row + 1].length = size_in_bytes;

      // delete the chars after cursor in the line
      editor->buff[*row].text[*col] = '\0';
      editor->buff[*row].length = *col + 1;
      refresh_line(*row, editor->buff[*row].text, *col + 1);
    }
    // handle printing, when no of lines is greater then screen_width
    if (*buff_index + 1 > editor_conf.screen_width) {
      render_lines(*row + 1,
                   editor_conf.win_offset + editor_conf.screen_width - 1,
                   editor);
    } else {
      render_lines(*row + 1, no_of_lines + *row, editor);
    }
  }
  (*row)++;
  *col = 0;
  editor->num_lines++;
  // if row at last line of the window screen
  if (*row + 1 > editor_conf.screen_width &&
      *row - editor_conf.win_offset == editor_conf.screen_width) {
    cursor_down_scroll(editor);
  }
  move_cursor(*row - editor_conf.win_offset, *col);
}

void enable_raw_mode(struct termios *raw_termios) {

  // disable cannonical mode(ICANON)
  raw_termios->c_lflag &= ~(ICANON | ECHO | IXON | ISIG);

  // return to the disk after 1 byte read
  (*raw_termios).c_cc[VMIN] = 1;
  raw_termios->c_cc[VTIME] = 0;

  // apply the modified attributes instantly
  tcsetattr(STDIN_FILENO, TCSANOW, raw_termios);
}

void disable_raw_mode(struct termios *orig_termios) {

  tcsetattr(STDIN_FILENO, TCSANOW, orig_termios);
}

void implement_escape_sequence(Editor_State *editor) {
  u8 bytes_waiting;
  ioctl(0, FIONREAD, &bytes_waiting);

  u8 second_byte;
  u8 third_byte;
  read(STDIN_FILENO, &second_byte, 1);
  read(STDIN_FILENO, &third_byte, 1);

  if (second_byte == '[') {
    switch (bytes_waiting) {
    case 2:
      switch (third_byte) {
      case 'A':
      case 'B':
      case 'C':
      case 'D':
        implement_arrow_keys(editor, third_byte);
        move_cursor(editor->pos.row - editor_conf.win_offset, editor->pos.col);
        return;
      }
    }
    // Flushes all received data that has not been read yet
    if (ioctl(STDIN_FILENO, TCFLSH, TCIFLUSH) < 0) {
      perror("ioctl flush failed");
    }
  }
}

void cursor_up_scroll(Editor_State *editor) {
  editor_conf.win_offset--;
  render_lines(editor_conf.win_offset,
               (editor_conf.screen_width - 1) + editor_conf.win_offset, editor);
}

void cursor_down_scroll(Editor_State *editor) {
  // row after the end of screen

  editor_conf.win_offset++;

  render_lines(editor_conf.win_offset, editor->pos.row, editor);
}

void check_if_buffer_overflowed(Editor_State *editor) {
  if (editor->buff_index + 1 >= editor->buff_capacity) {
    editor->buff_capacity *= 2;

    Line *add_string =
        (Line *)realloc(editor->buff, editor->buff_capacity * sizeof(Line));

    editor->buff = add_string;
  }
}

void check_if_text_overflowed(Editor_State *editor, u32 row) {

  u32 buff_index = editor->buff_index;
  if (editor->buff[row].length >= editor->buff[row].l_capacity) {
    // reallocate memory
    editor->buff[row].l_capacity *= 2;
    u8 *add_memory = realloc(editor->buff[row].text,
                             editor->buff[row].l_capacity * sizeof(char));
    editor->buff[row].text = add_memory;
  }
}

// while (1) {
//   store_each_char();

// char bytes_waiting;
// ioctl(0, FIONREAD, &bytes_waiting);
// // printf("bytes_waiting: %d\n", bytes_waiting);
//
// if (c == 127) {
//   printf("you pressed: backspace\n");
//   continue;
// }
// if (c == 9) {
//   printf("you pressed: tab\n");
//   continue;
// }
// if (c == 32) {
//   printf("you pressed: space\n");
//   continue;
// }
// if (c == 10) {
//   printf("you pressed: enter\n");
//   continue;
// }
// if (c == 27) { // escape sequence
//   if (bytes_waiting == 3) {
//     char second_byte;
//     char third_byte;
//     char fourth_byte;
//     read(STDIN_FILENO, &second_byte, 1);
//     read(STDIN_FILENO, &third_byte, 1);
//     read(STDIN_FILENO, &fourth_byte, 1);
//
//     if (second_byte == '[' && fourth_byte == '~') {
//       if (third_byte == '5') {
//         printf("you pressed: page up\n");
//       } else if (third_byte == '6') {
//         printf("you pressed: page Down\n");
//       } else if (third_byte == '3') {
//         printf("you pressed: delete\n");
//       } else {
//         printf("i dont know\n");
//       }
//     } else {
//       printf("unknown key\n");
//     }
//     continue;
//   }
//
//   else if (bytes_waiting == 0) {
//     printf("ascii value: %d ascii char: esc\n...\n", c);
//     continue;
//   }
//
//   else if (bytes_waiting == 2) {
//     char second_byte;
//     char third_byte;
//     read(STDIN_FILENO, &second_byte, 1);
//     read(STDIN_FILENO, &third_byte, 1);
//
//     if (second_byte == 'O') {
//
//       char esc_sequence[3];
//       esc_sequence[0] = c;
//       esc_sequence[1] = second_byte;
//       esc_sequence[2] = third_byte;
//
//       if (strcmp(esc_sequence, "27OP")) {
//         printf("you pressed : f1\n");
//       } else if (third_byte == 'Q') {
//         printf("you pressed : f2\n");
//       } else if (third_byte == 'R') {
//         printf("you pressed : f3\n");
//       } else {
//         printf("unknown key\n");
//       }
//       continue;
//     } else if (second_byte == '[') {
//       if (third_byte == 'A') {
//         printf("you pressed : up arrow\n");
//       } else if (third_byte == 'B') {
//         printf("you pressed : down arrow\n");
//       } else if (third_byte == 'C') {
//         printf("you pressed : right arrow\n");
//       } else if (third_byte == 'D') {
//         printf("you pressed : Left arrow\n");
//       } else if (third_byte == 'H') {
//         printf("you pressed : Home\n");
//       } else if (third_byte == 'F') {
//         printf("you pressed : End\n");
//       } else {
//         printf("unknown key\n");
//       }
//       continue;
//     }
//   } else {
//     printf("unknown\n");
//   }
// }
// if (c == 'q') {
//   break;
// }
// printf("ascii value: %d ascii char: %c\n...............\n", c, c);
// }
