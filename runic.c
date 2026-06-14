#include <bits/posix2_lim.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
// NULL for a font
#define NULL_FONT (font){NULL, 0, NULL}
// len for a lsys derivation
#define DERIVATION_LEN 10000000
// len for a line in a bdf file
#define LINE_LEN 500000
#define MAX_LEN 100
#define RULE_LEN 32
#define AXIOM_LEN 32
#define PI 3.1415926535
//struct for a rule in lsystems
typedef struct {
    char source;
    char *transformation;
} rule;
//struct for a single pixel
typedef struct {
    unsigned char r, g, b;
} pixel;
//struct for the state of the turtle
typedef struct {
    double x, y, angle;
} state;

// a single character
typedef struct {
    int ascii_code;
    int dwx, dwy;
    int BBw, BBh, BBxoff, BByoff;
    char name[20];
    int **bitmap;
} character;

// the whole font;
typedef struct {
    char *name;
    int number_of_chars;
    character *vector;
} font;
//function to allocate a matrix of pixels
pixel **allocate_matrix(int height, int width) {
    pixel **matrix;
    int i, j;

    matrix = (pixel **)malloc(height * sizeof(pixel *));
    if (!matrix)
        return NULL;

    for (i = 0; i < height; i++) {
        matrix[i] = (pixel *)malloc(width * sizeof(pixel));
        if (!matrix[i]) {
            for (j = 0; j < i; j++)
                free(matrix[j]);
            free(matrix);
            return NULL;
        }
    }
    return matrix;
}
//function to convert a hex line from the bitmap to binary
void convert_hex_line_to_bin(char *hex_str, int *row_vector, int width) {
    int len = strlen(hex_str);
    for (int i = 0; i < len; i++) {
        int val = 0;
        char c = hex_str[i];
        if (c >= '0' && c <= '9') val = c - '0';
        else if (c >= 'A' && c <= 'F') val = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') val = c - 'a' + 10;

        for (int bit = 0; bit < 4; bit++) {
            int pos = i * 4 + bit;
            if (pos < width) {
                row_vector[pos] = (val >> (3 - bit)) & 1;
            }
        }
    }
}
//function to free the allocated space for a font
void free_font(font *f) {
    if (!f || !f->vector) return;
    for (int i = 0; i < f->number_of_chars; i++) {
        if (f->vector[i].bitmap) {
            for (int j = 0; j < f->vector[i].BBh; j++) {
                if (f->vector[i].bitmap[j])
                    free(f->vector[i].bitmap[j]);
            }
            free(f->vector[i].bitmap);
        }
    }
    if (f->vector)
        free(f->vector);
    if (f->name) free(f->name);
    f->vector = NULL;
    f->name = NULL;
    f->number_of_chars = 0;
}
//function to copy an image matrix and return the adress of the copy
pixel **copy_matrix(pixel **source, int w, int h) {
    pixel **destination;
    int i, j;

    if (!source)
        return NULL;

    destination = allocate_matrix(h, w);
    if (!destination)
        return NULL;

    for (i = 0; i < h; i++) {
        for (j = 0; j < w; j++)
            destination[i][j] = source[i][j];
    }
    return destination;
}
//draw a pixel in the matrix with a certain rgb colour
void draw_pixel(pixel **img_matrix, int w, int h, int x, int y,
                unsigned char r, unsigned char g, unsigned char b) {
    if (x >= 0 && x < w && y >= 0 && y < h) {
        img_matrix[y][x].r = r;
        img_matrix[y][x].g = g;
        img_matrix[y][x].b = b;
    }
}
//draw a line with x0 y0 coordinates and x1 y1 coordinates with a certain colour(calls draw_pixel to do so)
void draw_line(pixel **img_matrix, int w, int h, int x0, int y0,
               int x1, int y1, int r, int g, int b) {
    int dx, sx, dy, sy, err, e2;

    dx = abs(x1 - x0);
    sx = (x0 < x1) ? 1 : -1;
    dy = -abs(y1 - y0);
    sy = (y0 < y1) ? 1 : -1;
    err = dx + dy;

    while (1) {
        draw_pixel(img_matrix, w, h, x0, y0, r, g, b);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}
//function to load a font
void load_font(FILE **current_font_f, FILE **prev_font_f, char *filename, font *font_to_be_loaded) {
    free_font(font_to_be_loaded);
    FILE *font_temp_f = NULL;
    font_temp_f = *prev_font_f;
    *prev_font_f = *current_font_f;
    *current_font_f = fopen(filename, "r");
    //check if the filename is valid
	if (!*current_font_f) {
        *current_font_f = *prev_font_f;
        *prev_font_f = font_temp_f;
        free_font(font_to_be_loaded);
        printf("Failed to load %s\n", filename);
        return;
    }
    int k = 0;
    char *line = malloc(LINE_LEN * sizeof(char));
    fgets(line, LINE_LEN * sizeof(char), *current_font_f);
    line[strcspn(line, "\r\n")] = 0;
    //getting each line, extracting data that the font struct needs
	while (strcmp(line, "ENDFONT") != 0) {
        if (strncmp(line, "FONT", 4) == 0 && line[4] == ' ') {
            font_to_be_loaded->name = malloc(LINE_LEN * sizeof(char));
            strcpy(font_to_be_loaded->name, line + 5);
        } else if (strncmp(line, "CHARS", 5) == 0 && line[5] == ' ') {
            sscanf(line, "CHARS %d", &font_to_be_loaded->number_of_chars);
            font_to_be_loaded->vector = malloc(font_to_be_loaded->number_of_chars * sizeof(character));
        } else if (strncmp(line, "STARTCHAR", 9) == 0)
            sscanf(line, "STARTCHAR %s", font_to_be_loaded->vector[k].name);

        else if (strncmp(line, "ENCODING", 8) == 0)
            sscanf(line, "ENCODING %d", &font_to_be_loaded->vector[k].ascii_code);
        else if (strcmp(line, "ENDCHAR") == 0)
            k++;
        else if (strncmp(line, "DWIDTH", 6) == 0) {
            sscanf(line, "DWIDTH %d %d", &font_to_be_loaded->vector[k].dwx, &font_to_be_loaded->vector[k].dwy);
        } else if (strncmp(line, "BBX", 3) == 0) {
            sscanf(line, "BBX %d %d %d %d", &font_to_be_loaded->vector[k].BBw, &font_to_be_loaded->vector[k].BBh,
                   &font_to_be_loaded->vector[k].BBxoff, &font_to_be_loaded->vector[k].BByoff);
            font_to_be_loaded->vector[k].bitmap = malloc(font_to_be_loaded->vector[k].BBh * sizeof(int *));
        }
        if (strcmp(line, "BITMAP") == 0) {
            for (int i = 0; i < font_to_be_loaded->vector[k].BBh; i++) {
                fgets(line, LINE_LEN * sizeof(char), *current_font_f);
                line[strcspn(line, "\r\n")] = 0;
                font_to_be_loaded->vector[k].bitmap[i] = malloc(font_to_be_loaded->vector[k].BBw * sizeof(int));
                if (!font_to_be_loaded->vector[k].bitmap[i]) {
                    free_font(font_to_be_loaded);
                    free(line);
                    return;
                }
                convert_hex_line_to_bin(line, font_to_be_loaded->vector[k].bitmap[i], font_to_be_loaded->vector[k].BBw);
            }
        }
        fgets(line, LINE_LEN * sizeof(char), *current_font_f);
        line[strcspn(line, "\r\n")] = 0;
    }
    free(line);
    printf("Loaded %s (bitmap font %s)\n", filename, font_to_be_loaded->name);
    if (font_temp_f)
        fclose(font_temp_f);
    return;
}
//function to count a specific character in a string, used to determine how many times
//the turtle save-state is used in order to allocate a "perfect size" vector of states
int count_char(char *string, char target_char) {
    int count = 0;
    char *p;

    if (!string)
        return 0;

    p = string;
    while (*p != '\0') {
        if (*p == target_char)
            count++;
        p++;
    }
    return count;
}
//function to obtain the n-th derivation
char *derive(char *axiom, rule *rules_vector, int num_rules, int num_derivations) {
    char *copy, *current_derivation, *prev_derivation;
    int i, j, k, pos, prev_len, found;

    if (num_derivations == 0) {
        copy = (char *)malloc((strlen(axiom) + 1) * sizeof(char));
        if (!copy)
            return NULL;
        strcpy(copy, axiom);
        return copy;
    } else if (num_derivations > 0) {
        current_derivation = (char *)malloc(DERIVATION_LEN * sizeof(char));
        prev_derivation = (char *)malloc(DERIVATION_LEN * sizeof(char));
        if (!current_derivation || !prev_derivation)
            return NULL;
//there are 2 strings used in order to generate one from the other
        strcpy(prev_derivation, axiom);
        for (i = 1; i <= num_derivations; i++) {
            strcpy(current_derivation, "");
            pos = 0;
            prev_len = strlen(prev_derivation);
            for (j = 0; j < prev_len; j++) {
                found = 0;
                for (k = 0; k < num_rules; k++) {
                    if (prev_derivation[j] == rules_vector[k].source) {
                        strcpy(current_derivation + pos,
                               rules_vector[k].transformation);
                        pos += strlen(rules_vector[k].transformation);
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    current_derivation[pos] = prev_derivation[j];
                    pos++;
                }
            }
            current_derivation[pos] = '\0';
            strcpy(prev_derivation, current_derivation);
        }
        free(prev_derivation);
        return current_derivation;
    }
    return NULL;
}
//function to deallocate a pixel matrix
void deallocate_matrix(pixel **matrix, int height) {
    int i;
    if (!matrix)
        return;
    for (i = 0; i < height; i++)
        free(matrix[i]);
    free(matrix);
}
//function that is used to load a previous different image, is used both for undo
//and redo
int undo_redo_LOAD(FILE **f_to_be_removed, FILE **f_to_be_loaded,
                   pixel ***img_matrix, int *w, int *h) {
    FILE *f_temp = NULL;
    char format[3];
    int new_w, new_h, max_val, i, j;
    unsigned char buffer[3];
    if (img_matrix && *img_matrix) {
        deallocate_matrix(*img_matrix, *h);
        *img_matrix = NULL;
    }
    *h = 0;
    *w = 0;
    if (f_to_be_loaded && *f_to_be_loaded) {
        rewind(*f_to_be_loaded);
        if (fscanf(*f_to_be_loaded, "%2s", format) != 1)
            return -1;
        if (fscanf(*f_to_be_loaded, "%d %d", &new_w, &new_h) != 2)
            return -1;
        if (fscanf(*f_to_be_loaded, "%d", &max_val) != 1)
            return -1;
        fgetc(*f_to_be_loaded);
        *img_matrix = allocate_matrix(new_h, new_w);
        if (*img_matrix) {
            *w = new_w;
            *h = new_h;
            for (i = 0; i < new_h; i++) {
                for (j = 0; j < new_w; j++) {
                    if (fread(buffer, 1, 3, *f_to_be_loaded) == 3) {
                        (*img_matrix)[i][j].r = buffer[0];
                        (*img_matrix)[i][j].g = buffer[1];
                        (*img_matrix)[i][j].b = buffer[2];
                    }
                }
            }
        }
        f_temp = *f_to_be_removed;
        *f_to_be_removed = *f_to_be_loaded;
        *f_to_be_loaded = f_temp;
        return 0;
    }
    f_temp = *f_to_be_removed;
    *f_to_be_removed = *f_to_be_loaded;
    *f_to_be_loaded = f_temp;
    return 1;
}
//the turtle function
void turtle(int x_start, int y_start, int step, double angle,
            double increment, int n, char r, char g, char b,
            char *axiom, int num_rules, rule *rules,
            pixel **img_matrix, int w, int h) {
    char *path_string;
    double current_x, current_y, current_angle, rad, next_x, next_y;
    int len, m, dim, k, x0_mat, y0_mat, x1_mat, y1_mat;
    state *S;
    //the actions that the turtle will do are obtained from deriving the lsys
	path_string = derive(axiom, rules, num_rules, n);
    if (!path_string)
        return;
    current_x = (double)x_start;
    current_y = (double)y_start;
    current_angle = angle;
    len = strlen(path_string);
    m = 0;
    dim = count_char(path_string, '[');
    S = malloc(dim * sizeof(state));
    if (!S) {
        free(path_string);
        return;
    }
	//going through the path string, processing only the charaters that matter
    for (k = 0; k < len; k++) {
        if (path_string[k] == 'F') {
            rad = current_angle * (PI / 180.0);
            next_x = current_x + (double)step * cos(rad);
            next_y = current_y + (double)step * sin(rad);
            x0_mat = (int)round(current_x);
            y0_mat = h - 1 - (int)round(current_y);
            x1_mat = (int)round(next_x);
            y1_mat = h - 1 - (int)round(next_y);
            draw_line(img_matrix, w, h, x0_mat, y0_mat,
                      x1_mat, y1_mat, r, g, b);
            current_x = next_x;
            current_y = next_y;
        } else if (path_string[k] == '+') {
            current_angle += increment;
        } else if (path_string[k] == '-') {
            current_angle -= increment;
        } else if (path_string[k] == '[') {
            S[m].x = current_x;
            S[m].y = current_y;
            S[m].angle = current_angle;
            m++;
        } else if (path_string[k] == ']') {
            m--;
            current_x = S[m].x;
            current_y = S[m].y;
            current_angle = S[m].angle;
        }
    }
    free(S);
    free(path_string);
}
//undo redo for the lsystems, does the change between two lsystems if possible,
//if not, it just uninstalls the current one
int undo_redo(FILE **f_to_be_removed, FILE **f_to_be_loaded,
              rule **rules_vector, int *num_rules, char *axiom) {
    FILE *f_temp = NULL;
    int i;

    if (rules_vector && *rules_vector) {
        for (i = 0; i < *num_rules; i++) {
            if ((*rules_vector)[i].transformation)
                free((*rules_vector)[i].transformation);
        }
        free(*rules_vector);
        *rules_vector = NULL;
    }
    strcpy(axiom, "\0");
    *num_rules = 0;
    if (f_to_be_loaded && *f_to_be_loaded) {
        rewind(*f_to_be_loaded);
        fgets(axiom, AXIOM_LEN, *f_to_be_loaded);
        axiom[strcspn(axiom, "\n")] = 0;
        fscanf(*f_to_be_loaded, "%d", num_rules);
        *rules_vector = (rule *)malloc(*num_rules * sizeof(rule));
        if (*rules_vector) {
            for (i = 0; i < *num_rules; i++) {
                (*rules_vector)[i].transformation =
                    (char *)malloc(RULE_LEN);
                if ((*rules_vector)[i].transformation) {
                    fscanf(*f_to_be_loaded, " %c %s",
                           &(*rules_vector)[i].source,
                           (*rules_vector)[i].transformation);
                }
            }
        }
        f_temp = *f_to_be_removed;
        *f_to_be_removed = *f_to_be_loaded;
        *f_to_be_loaded = f_temp;
        return 0;
    }
    f_temp = *f_to_be_removed;
    *f_to_be_removed = *f_to_be_loaded;
    *f_to_be_loaded = f_temp;
    return 1;
}
//function to save an image matrix to a ppm file
void save_img(char *filename, pixel **img_matrix, int w, int h) {
    FILE *f;
    int i, j;

    if (!img_matrix) {
        printf("No image loaded\n");
        return;
    }
    f = fopen(filename, "wb");
    if (!f) {
        printf("No image loaded");
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < h; i++) {
        for (j = 0; j < w; j++) {
            fwrite(&img_matrix[i][j], sizeof(pixel), 1, f);
        }
    }
    fclose(f);
    printf("Saved %s\n", filename);
}
//function to load an image from a ppm file
int load_img(char *command, FILE **f_current, FILE **f_prev,
             int *width, int *height, pixel ***img_matrix) {
    FILE *f_temp;
    char format[3];
    int new_w, new_h, max_val, i, j;
    unsigned char buffer[3];

    f_temp = *f_prev;
    *f_prev = *f_current;
    *f_current = fopen(command + 5, "rb");
    if (!*f_current) {
        *f_current = *f_prev;
        *f_prev = f_temp;
        return 1;
    }
    if (f_temp)
        fclose(f_temp);

    if (fscanf(*f_current, "%2s", format) != 1)
        return 1;
    if (fscanf(*f_current, "%d %d", &new_w, &new_h) != 2)
        return 1;
    if (fscanf(*f_current, "%d", &max_val) != 1)
        return 1;
    fgetc(*f_current);

    if (img_matrix && *img_matrix) {
        deallocate_matrix(*img_matrix, *height);
        *img_matrix = NULL;
    }
    *img_matrix = allocate_matrix(new_h, new_w);
    if (!*img_matrix)
        return 1;

    *width = new_w;
    *height = new_h;
    for (i = 0; i < new_h; i++) {
        for (j = 0; j < new_w; j++) {
            if (fread(buffer, 1, 3, *f_current) != 3)
                return 1;
            (*img_matrix)[i][j].r = buffer[0];
            (*img_matrix)[i][j].g = buffer[1];
            (*img_matrix)[i][j].b = buffer[2];
        }
    }
    return 0;
}
//function to type the message, calls the draw_pixel function for each pixel
void type(pixel **img_matrix, int w, int h, font *f, char *message,
          int x_orig, int y_orig, unsigned char r, unsigned char g, unsigned char b) {
    int current_x = x_orig;
    int matrix_baseline_y = (h - 1) - y_orig;
    for (int m = 0; m < (int)strlen(message); m++) {
        int code = (unsigned char)message[m];
        character *c = NULL;
        //finding the character to be written in the font
		for (int k = 0; k < f->number_of_chars; k++) {
            if (f->vector[k].ascii_code == code) {
                c = &f->vector[k];
                break;
            }
        }
        if (!c) continue;
        //setting start coordinates
		int start_x = current_x + c->BBxoff;
        int start_y = matrix_baseline_y - c->BByoff - (c->BBh - 1);
        //drawing the letter pixel by pixe;
		for (int i = 0; i < c->BBh; i++) {
            for (int j = 0; j < c->BBw; j++) {
                if (c->bitmap[i][j] == 1) {
                    draw_pixel(img_matrix, w, h, start_x + j, start_y + i, r, g, b);
                }
            }
        }
        current_x += c->dwx;
    }
}
//function to load an lsystem
int load_lsys(char *command, FILE **f_current, FILE **f_prev,
              rule **rules_vector, int *num_rules, char *axiom) {
    FILE *f_temp;
    int i;
    f_temp = *f_prev;
    *f_prev = *f_current;
    *f_current = fopen(command + 8, "r");
    if (!*f_current) {
        *f_current = *f_prev;
        *f_prev = f_temp;
        return 1;
    }
    //freeing the prev lsys here
	if (f_temp)
        fclose(f_temp);
    if (rules_vector && *rules_vector) {
        for (i = 0; i < *num_rules; i++) {
            if ((*rules_vector)[i].transformation)
                free((*rules_vector)[i].transformation);
        }
        free(*rules_vector);
        *rules_vector = NULL;
    }
//loading the lsys begins here
    fgets(axiom, AXIOM_LEN, *f_current);
    axiom[strcspn(axiom, "\n")] = 0;
    fscanf(*f_current, "%d", num_rules);
    *rules_vector = (rule *)malloc(*num_rules * sizeof(rule));
    if (*rules_vector) {
        for (i = 0; i < *num_rules; i++) {
            (*rules_vector)[i].transformation =
                (char *)malloc(RULE_LEN);
            if ((*rules_vector)[i].transformation) {
                fscanf(*f_current, " %c %s",
                       &(*rules_vector)[i].source,
                       (*rules_vector)[i].transformation);
            }
        }
    } else {
        return 1;
    }
    return 0;
}
//branch to validate commands, anything that does not match the actual command name is invalid
//and won't even be ran, some parameter format checking is done
int command_is_valid(char *command) {
    char command_temp[100], *p;
    int cnt, len, i;
    if (strcmp(command, "UNDO") == 0)
        return 0;
    if (strcmp(command, "BITCHECK") == 0)
        return 0;
    if (strcmp(command, "REDO") == 0)
        return 0;
    if (strncmp(command, "LSYSTEM", 7) == 0 && command[7] == ' ' &&
        !strchr(command + 8, ' '))
        return 0;
    if (strncmp(command, "LOAD", 4) == 0 && command[4] == ' ' &&
        !strchr(command + 5, ' '))
        return 0;
    if (strncmp(command, "SAVE", 4) == 0 && command[4] == ' ' &&
        !strchr(command + 5, ' '))
        return 0;
    if(strncmp(command,"FONT",4) == 0 && command[4] == ' ')
        return 0;
    if (strncmp(command, "TURTLE", 6) == 0 && command[6] == ' ') {
        strcpy(command_temp, command);
        cnt = 0;
        p = strtok(command_temp + 6, " ");
        while (p) {
            cnt++;
            len = strlen(p);
            for (i = 0; i < len; i++) {
                if (isdigit((unsigned char)p[i]) == 0)
                    return 1;
            }
            p = strtok(NULL, " ");
        }
        return (cnt == 9) ? 0 : 1;
    }
    if (strncmp(command, "TYPE", 4) == 0)
    {
            return 0;
    }
    if (strncmp(command, "DERIVE", 6) == 0 && command[6] == ' ' &&
        !strchr(command + 7, ' ')) {
        len = strlen(command);
        for (i = 7; i < len; i++) {
            if (isdigit((unsigned char)command[i]) == 0)
                return 1;
        }
        return 0;
    }

    return 1;
}
//function to get the value of a pixel that can be misinterpreted
void get_modified_pixel(pixel **img_matrix, int row, int col, int channel,
                        unsigned char bad_val, int *r_out, int *g_out,
                        int *b_out) {
    *r_out = img_matrix[row][col].r;
    *g_out = img_matrix[row][col].g;
    *b_out = img_matrix[row][col].b;
    if (channel == 0)
        *r_out = bad_val;
    else if (channel == 1)
        *g_out = bad_val;
    else if (channel == 2)
        *b_out = bad_val;
}
//Function that scans for the 0010 or 1101 patterns that can be found withing the image .ppm file
//works across bytes
void bitcheck(pixel **img_matrix, int w, int h) {
    int i, j, k, b, start, bit_i, r_bad, g_bad, b_bad, r3, r2, r1, r0;
    int has_prev, prev_r, prev_c, prev_k, error_code, replace, glob_idx;
    int shift, bit_val;
    unsigned char prev_byte, val, temp_prev, temp_curr;
    int bits_16[16], bits_8[8], new_bits[4], indices[4], nibble;

    if (!img_matrix) {
        printf("No image loaded\n");
        return;
    }
    // Initialize state to track the "previous" byte in the stream
	has_prev = 0;
    prev_byte = 0;
    prev_r = -1;
    prev_c = -1;
    prev_k = -1;
    // Traverse every pixel (i, j) and every channel
	for (i = 0; i < h; i++) {
        for (j = 0; j < w; j++) {
            for (k = 0; k < 3; k++) {
                if (k == 0)
                    val = img_matrix[i][j].r;
                else if (k == 1)
                    val = img_matrix[i][j].g;
                else
                    val = img_matrix[i][j].b;
                if (has_prev) {
                    //the pattern can be across different bytes or in a single byte
					for (b = 0; b < 8; b++)
                        bits_16[b] = (prev_byte >> (7 - b)) & 1;//0-7
                    for (b = 0; b < 8; b++)
                        bits_16[8 + b] = (val >> (7 - b)) & 1;//8-15
                    //we use the nible variable as a window
					for (start = 5; start <= 12; start++) {
                        nibble = 0;
                        nibble |= (bits_16[start] << 3);
                        nibble |= (bits_16[start + 1] << 2);
                        nibble |= (bits_16[start + 2] << 1);
                        nibble |= (bits_16[start + 3] << 0);
                        // check for 2 (0010) or 13(1101)
						error_code = -1;
                        if (nibble == 2)
                            error_code = 0;
                        if (nibble == 13)
                            error_code = 1;
                        if (error_code != -1) {
                            // Determine replacement value: 0 for code 0, 15 (1111) for code 1
							replace = (error_code == 0) ? 0 : 15;
                            r3 = (replace >> 3) & 1;
                            r2 = (replace >> 2) & 1;
                            r1 = (replace >> 1) & 1;
                            r0 = (replace >> 0) & 1;
                            temp_prev = prev_byte;
                            temp_curr = val;
                            indices[0] = start;
                            indices[1] = start + 1;
                            indices[2] = start + 2;
                            indices[3] = start + 3;
                            new_bits[0] = r3;
                            new_bits[1] = r2;
                            new_bits[2] = r1;
                            new_bits[3] = r0;
                            for (bit_i = 0; bit_i < 4; bit_i++) {
                                glob_idx = indices[bit_i];
                                bit_val = new_bits[bit_i];
                                if (glob_idx < 8) {
                                    shift = 7 - glob_idx;
                                    if (bit_val)
                                        temp_prev |= (1 << shift);
                                    else
                                        temp_prev &= ~(1 << shift);
                                } else {
                                    shift = 7 - (glob_idx - 8);
                                    if (bit_val)
                                        temp_curr |= (1 << shift);
                                    else
                                        temp_curr &= ~(1 << shift);
                                }
                            }
                            //report warnings
							if (temp_prev != prev_byte) {
                                get_modified_pixel(img_matrix, prev_r,
                                           prev_c, prev_k, temp_prev,
                                           &r_bad, &g_bad, &b_bad);
                                printf("Warning: pixel at (%d, %d) may be read as (%d, %d, %d)\n",
                                       prev_c, h - 1 - prev_r, r_bad, g_bad, b_bad);
                            }
                            if (temp_curr != val) {
                                get_modified_pixel(img_matrix, i, j, k,
                                           temp_curr, &r_bad, &g_bad, &b_bad);
                                printf("Warning: pixel at (%d, %d) may be read as (%d, %d, %d)\n",
                                       j, h - 1 - i, r_bad, g_bad, b_bad);
                            }
                        }
                    }
                } else {//case in which we check on one byte
                    for (b = 0; b < 8; b++)
                        bits_8[b] = (val >> (7 - b)) & 1;
                    for (start = 0; start <= 4; start++) {
                        nibble = 0;
                        nibble |= (bits_8[start] << 3);
                        nibble |= (bits_8[start + 1] << 2);
                        nibble |= (bits_8[start + 2] << 1);
                        nibble |= (bits_8[start + 3] << 0);
                        error_code = -1;
                        if (nibble == 2)
                            error_code = 0;
                        if (nibble == 13)
                            error_code = 1;
                        if (error_code != -1) {
                            replace = (error_code == 0) ? 0 : 15;
                            temp_curr = val;
                            new_bits[0] = (replace >> 3) & 1;
                            new_bits[1] = (replace >> 2) & 1;
                            new_bits[2] = (replace >> 1) & 1;
                            new_bits[3] = (replace & 1);
                            for (bit_i = 0; bit_i < 4; bit_i++) {
                                glob_idx = start + bit_i;
                                shift = 7 - glob_idx;
                                if (new_bits[bit_i])
                                    temp_curr |= (1 << shift);
                                else
                                    temp_curr &= ~(1 << shift);
                            }
                            if (temp_curr != val) {
                                get_modified_pixel(img_matrix, i, j, k,
                                           temp_curr, &r_bad, &g_bad, &b_bad);
                                printf("Warning: pixel at (%d, %d) may be read as (%d, %d, %d)\n",
                                       j, h - 1 - i, r_bad, g_bad, b_bad);
                            }
                        }
                    }
                }
                prev_byte = val;
                prev_r = i;
                prev_c = j;
                prev_k = k;
                has_prev = 1;
            }
        }
    }
}
//main function
int main(void) {
    FILE *f_current = NULL, *f_prev = NULL, *f_img_current = NULL, *f_img_prev = NULL, *font_f_current = NULL, *font_f_prev = NULL;
    pixel **img_prev = NULL, **img_matrix = NULL, **img_temp = NULL;
    int w, h, h_prev, num_rules = 0, undoable = 0, redoable = 0, id_last_command = 0;
    int x_start, y_start, step, lsys_n, r, g, b, num_derivations, i;
    double initial_angle, angle_increment;
    char *command, *axiom, *current_msg, *prev_msg, *temp_msg, *message, *prev_font_command;
    rule *rules_vector = NULL;
    font current_font = {NULL, 0, NULL}, prev_font = {NULL, 0, NULL};
    command = (char *)malloc(MAX_LEN);
    prev_font_command = (char *)malloc(MAX_LEN);
    axiom = (char *)malloc(AXIOM_LEN);
    current_msg = (char *)malloc(MAX_LEN);
    prev_msg = (char *)malloc(MAX_LEN);
    temp_msg = (char *)malloc(MAX_LEN);
    current_msg[0] = '\0';
    prev_msg[0] = '\0';
    temp_msg[0] = '\0';
    //first command
	if (!fgets(command, MAX_LEN, stdin))
        return 0;
    command[strcspn(command, "\n")] = 0;
    //while loop, exit condition is the input "EXIT"
	while (strcmp("EXIT", command) != 0) {
        if (command_is_valid(command) == 0) {//only valid commands are processed
            if (strncmp(command, "LSYSTEM", 7) == 0) {//load an lsys branch
                if (load_lsys(command, &f_current, &f_prev, &rules_vector, &num_rules, axiom) == 0) {
                    strcpy(prev_msg, current_msg);
                    sprintf(current_msg, "Loaded %s (L-system with %d rules)", command + 8, num_rules);
                    printf("%s\n", current_msg);
                    undoable = 1;
                    redoable = 0;
                    id_last_command = 1;
                } else
                    printf("Failed to load %s\n", command + 8);
            } else if (strncmp(command, "LOAD", 4) == 0) {//load a ppm file branch
                h_prev = h;
                if (load_img(command, &f_img_current, &f_img_prev, &w, &h, &img_matrix) == 0) {
                    strcpy(prev_msg, current_msg);
                    sprintf(current_msg, "Loaded %s (PPM image %dx%d)", command + 5, w, h);
                    printf("%s\n", current_msg);
                    undoable = 1;
                    redoable = 0;
                    id_last_command = 2;
                    deallocate_matrix(img_prev, h_prev);
                    img_prev = NULL;
                } else
                    printf("Failed to load %s\n", command + 5);
            }
            else if(strncmp(command, "FONT", 4) == 0) {//load a font branch
                prev_font = current_font;
                current_font = NULL_FONT;
                load_font(&font_f_current, &font_f_prev, command + 5, &current_font);
                if (current_font.name && current_font.vector) {
                    free_font(&prev_font);
                    undoable = 1;
                    id_last_command = 4;
                    strcpy(prev_font_command, command + 5);
                    strcpy(prev_msg, current_msg);
                } else {
                    current_font = prev_font;
                }
            }
            else if(strncmp(command, "TYPE", 4) == 0) {//type branch
                if(img_matrix == NULL)
                    printf("No image loaded\n");
                else if(current_font.name == NULL || current_font.vector == NULL)
                    printf("No font loaded\n");
                else {
                    int tx = 0, ty = 0, tr = 0, tg = 0, tb = 0;
                    char str_buf[MAX_LEN] = "";
                    sscanf(command + 6, "%[^\"]\" %d %d %d %d %d", str_buf, &tx, &ty, &tr, &tg, &tb);
                    if (img_prev) deallocate_matrix(img_prev, h_prev);
                    h_prev = h;
                    img_prev = copy_matrix(img_matrix, w, h);
                    type(img_matrix, w, h, &current_font, str_buf, tx, ty,
                         (unsigned char)tr, (unsigned char)tg, (unsigned char)tb);

                    strcpy(prev_msg, current_msg);
                    strcpy(current_msg, "Text written");
                    printf("%s\n", current_msg);
                    undoable = 1;
                    id_last_command = 5;
                }
            }
            else if (strncmp(command, "SAVE", 4) == 0)//save branch
                save_img(command + 5, img_matrix, w, h);
            else if (strcmp(command, "BITCHECK") == 0) {//bitcheck branch
                if (!img_matrix)
                    printf("No image loaded\n");
                else
                    bitcheck(img_matrix, w, h);
            } else if (strncmp(command, "TURTLE", 6) == 0) {//turtle branch
                if (!f_current || !rules_vector)
                    printf("No L-system loaded\n");
                else if (!f_img_current || !img_matrix)
                    printf("No image loaded\n");
                else {
                    if (sscanf(command + 7, "%d %d %d %lf %lf %d %d %d %d", &x_start, &y_start, &step,
                               &initial_angle, &angle_increment, &lsys_n, &r, &g, &b) == 9) {
                        if (img_prev)
                            deallocate_matrix(img_prev, h_prev);
                        h_prev = h;
                        img_prev = copy_matrix(img_matrix, w, h);
                        turtle(x_start, y_start, step, initial_angle, angle_increment, lsys_n,
                               r, g, b, axiom, num_rules, rules_vector, img_matrix, w, h);
                        strcpy(prev_msg, current_msg);
                        strcpy(current_msg, "Drawing done");
                        printf("Drawing done\n");
                        undoable = 1;
                        id_last_command = 3;
                    }
                }
            } else if (strncmp(command, "DERIVE", 6) == 0) {//derive branch
                if (f_current) {
                    num_derivations = atoi(command + 7);
                    message = derive(axiom, rules_vector, num_rules, num_derivations);
                    if (message) {
                        printf("%s\n", message);
                        free(message);
                    }
                } else
                    printf("No L-system loaded\n");
            } else if (strcmp(command, "UNDO") == 0) {//undo
                if (undoable == 0)
                    printf("Nothing to undo\n");
                else {
                    if (id_last_command == 1)//undo for lsys
                        undo_redo(&f_current, &f_prev, &rules_vector, &num_rules, axiom);
                    else if (id_last_command == 2)//undo for image loading
                        undo_redo_LOAD(&f_img_current, &f_img_prev, &img_matrix, &w, &h);
                    else if (id_last_command == 3) {
                        img_temp = img_matrix;
                        img_matrix = img_prev;
                        img_prev = img_temp;
                    }
                    else if(id_last_command == 4) {//undo for font loading
                        free_font(&current_font);
                    }
                    else if(id_last_command == 5) {//undo for typing
                        img_temp = img_matrix;
                        img_matrix = img_prev;
                        img_prev = img_temp;
                    }

                    strcpy(temp_msg, current_msg);
                    strcpy(current_msg, prev_msg);
                    strcpy(prev_msg, temp_msg);
                    undoable = 0;
                    redoable = 1;
                }
            } else if (strcmp(command, "REDO") == 0) {//REDO branch, simmilar to UNDO
                if (redoable == 0)
                    printf("Nothing to redo\n");
                else {
                    if (id_last_command == 1)
                        undo_redo(&f_current, &f_prev, &rules_vector, &num_rules, axiom);
                    else if (id_last_command == 2)
                        undo_redo_LOAD(&f_img_current, &f_img_prev, &img_matrix, &w, &h);
                    else if (id_last_command == 3) {
                        img_temp = img_matrix;
                        img_matrix = img_prev;
                        img_prev = img_temp;
                    }
                    else if(id_last_command == 4) {
                        load_font(&font_f_current, &font_f_prev, prev_font_command, &current_font);
                    }
                    else if(id_last_command == 5) {
                        img_temp = img_matrix;
                        img_matrix = img_prev;
                        img_prev = img_temp;
                    }
                    strcpy(temp_msg, current_msg);
                    strcpy(current_msg, prev_msg);
                    strcpy(prev_msg, temp_msg);
                    undoable = 1;
                    redoable = 0;
                    if(current_msg[0] != '\0')
                        printf("%s\n", current_msg);
                }
            }
        } else
            printf("Invalid command\n");
        if (!fgets(command, MAX_LEN, stdin))//read a new command
            break;
        command[strcspn(command, "\n")] = 0;
    }
    //freeing allocated space
	deallocate_matrix(img_matrix, h);
    deallocate_matrix(img_prev, h_prev);
    if (rules_vector) {
        for (i = 0; i < num_rules; i++)
            free(rules_vector[i].transformation);
        free(rules_vector);
    }
    if(current_font.vector || current_font.name)
        free_font(&current_font);
    if(prev_font.vector || prev_font.name)
        free_font(&prev_font);
    free(axiom);
    free(command);
    free(current_msg);
    free(prev_msg);
    free(temp_msg);
    free(prev_font_command);
    if (f_current) fclose(f_current);
    if (f_prev) fclose(f_prev);
    if (f_img_current) fclose(f_img_current);
    if (f_img_prev) fclose(f_img_prev);
    if (font_f_prev) fclose(font_f_prev);
    if (font_f_current) fclose(font_f_current);
    return 0;
}