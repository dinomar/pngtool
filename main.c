#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <argp.h>
#include <string.h>

const char *argp_program_version = "pngtool 1.0";
static char doc[] = "pngtool -- A utility to inject or read custom PNG chunks";

/* Define the possible modes */
enum mode { MODE_NONE, MODE_INJECT, MODE_READ };

/* Structure to store parsed arguments */
struct arguments {
    enum mode mode;
    char *input_file;
    char *output_file;
    char *header;
    char *data_string;
    char *data_file;
};

/* Define the options */
static struct argp_option options[] = {
    {"input",  'i', "FILE",   0, "Input PNG file", 0},
    {"output", 'o', "FILE",   0, "Output PNG file (inject mode only)", 0},
    {"header", 'h', "CHUNK",  0, "4-character chunk header e.g. 'myCH'", 0},
    {"data",   'd', "STRING", 0, "Custom data string to inject", 0},
    {"file",   'f', "FILE",   0, "File containing data to inject", 0},
    {0}
};

/* Parser function */
static error_t parse_opt(int key, char *arg, struct argp_state *state) {
    struct arguments *arguments = state->input;

    switch (key) {
        case 'i': arguments->input_file = arg; break;
        case 'o': arguments->output_file = arg; break;
        case 'h':
            if (strlen(arg) != 4) argp_error(state, "Header must be exactly 4 characters.");
            arguments->header = arg;
            break;
        case 'd': arguments->data_string = arg; break;
        case 'f': arguments->data_file = arg; break;

        case ARGP_KEY_ARG:
            if (strcmp(arg, "inject") == 0) arguments->mode = MODE_INJECT;
            else if (strcmp(arg, "read") == 0) arguments->mode = MODE_READ;
            else argp_usage(state);
            break;

        case ARGP_KEY_END:
            if (arguments->mode == MODE_NONE) argp_usage(state);
            if (arguments->mode == MODE_INJECT) {
                if (!arguments->input_file)
                    argp_error(state, "Input file (-i) is required.");
                if (!arguments->header)
                    argp_error(state, "Header (-h) is required.");
                if (strlen(arguments->header) != 4)
                    argp_error(state, "Header must be 4 characters.");
                if (!arguments->data_string && !arguments->data_file)
                    argp_error(state, "No custom data to inject provided. Data (-d) or File (-f) is required.");
                if (!arguments->output_file)
                    argp_error(state, "Output file (-o) is required for inject mode.");
            }
            if (arguments->mode == MODE_READ) {
                if (!arguments->input_file)
                    argp_error(state, "Input file (-i) is required.");
                if (!arguments->header)
                    argp_error(state, "header (-h) is required.");
            }
            break;

        default: return ARGP_ERR_UNKNOWN;
    }
    return 0;
}

static struct argp argp = {options, parse_opt, "COMMAND", doc};

void write_png_file(char *filename, char *header, int width, int height, png_bytep *row_pointers, char *data) {
	FILE *fp = fopen(filename, "wb");
	if (fp == NULL) {
		fprintf(stderr, "Error: Failed to open file %s\n", filename);
		exit(1);
	}

	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (png == NULL) {
		fprintf(stderr, "Error: Failed to allocate png write structure.");
		exit(1);
	}

	png_infop info = png_create_info_struct(png);
	if (info == NULL) {
		fprintf(stderr, "Error: Failed to allocate png info structure.");
		exit(1);
	}

	if (setjmp(png_jmpbuf(png))) {
		png_destroy_write_struct(&png, &info);
		fclose(fp);
		fprintf(stderr, "Error: Failed to write to file %s\n", filename);
		exit(1);
	}

	png_init_io(png, fp);


	// Inject custom chunk
	png_unknown_chunk chunk;
	// Set chunk name
	strcpy((char*)chunk.name, header);
	chunk.data = (png_bytep)data;
	chunk.size = strlen(data);
	// Set chunk location
	chunk.location = PNG_HAVE_IHDR;
	// Register custom chunk in the info structure
	png_set_unknown_chunks(png, info, &chunk, 1);
	// Force libpng to keep custom chunk
	png_set_keep_unknown_chunks(png, PNG_HANDLE_CHUNK_ALWAYS, (png_bytep)header, 1);


	// Build output file
	png_set_IHDR(png, info, width, height, 8,
		     PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
		     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);

	png_write_info(png, info);
	png_write_image(png, row_pointers);
	png_write_end(png, NULL);

	png_destroy_write_struct(&png, &info);

	// Clean up
	fclose(fp);
}

png_bytep *read_png_file(png_structp png, png_infop info, char *filename, char *header, int *width, int *height) {

    FILE *fp = fopen(filename, "rb");
	if (fp == NULL) {
		fprintf(stderr, "Error: Failed to open file %s\n", filename);
		exit(1);
	}

    // Handle libpng errors
	if (setjmp(png_jmpbuf(png))) {
		png_destroy_read_struct(&png, &info, NULL);
		fclose(fp);
		fprintf(stderr, "Error: failed to read input file.");
		exit(1);
	}

    // Read file info
	png_init_io(png, fp);

    // Set libpng to keep custom chunks.
	png_set_keep_unknown_chunks(png, PNG_HANDLE_CHUNK_ALWAYS, (png_bytep)header, 1); // TODO: Test without, moving to main.

	png_read_info(png, info);

	if (width != NULL && height != NULL) {
        (*width) = png_get_image_width(png, info);
        (*height) = png_get_image_height(png, info);
	}

	// Allocate memory for image data
    png_bytep *row_pointers = (png_bytep*)malloc(sizeof(png_bytep) * (*height));
	for (int y = 0; y < (*height); y++) {
		row_pointers[y] = (png_byte*)malloc(png_get_rowbytes(png, info));
	}

	png_read_image(png, row_pointers);

	fclose(fp);
	return row_pointers;
}

char* read_file_text(const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (!f) {
        fprintf(stderr, "Error: Failed to open file %s\n", filename);
		exit(1);
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *buffer = malloc(len + 1);
    if (buffer == NULL) {
        fprintf(stderr, "Error: Failed allocate buffer for file %s\n", filename);
		exit(1);
    }

    fread(buffer, 1, len, f);
    buffer[len] = '\n';

    fclose(f);
    return buffer;
}

int main(int argc, char **argv) {
    struct arguments arguments = {MODE_NONE, NULL, NULL, NULL, NULL, NULL};

    argp_parse(&argp, argc, argv, 0, 0, &arguments);

    // Initialize png structures
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = png_create_info_struct(png);


    if (arguments.mode == MODE_INJECT) {
        printf("Mode: Inject\n\n");
        printf("Input file: %s\n", arguments.input_file);
        printf("Output file: %s\n", arguments.output_file);
        printf("Header: %s\n", arguments.header);

        // Read input file.
        int width, height;
        png_bytep *row_pointers = read_png_file(png, info, arguments.input_file, arguments.header, &width, &height);
        printf("Read file: %d x %d\n", width, height);

        // Write output file.
        char *data = NULL;
        if (arguments.data_file) {
            data = read_file_text(arguments.data_file);
        } else {
            data = arguments.data_string;
        }

        write_png_file(arguments.output_file, arguments.header, width, height, row_pointers, data);
        printf("Injected '%s' into %s", arguments.header, arguments.output_file);

        // Clean up
        png_destroy_read_struct(&png, &info, NULL);
        for (int y = 0; y < height; y++) {
            free(row_pointers[y]);
        }
        free(row_pointers);

        if (arguments.data_file) {
            free(data);
        }
    } else if (arguments.mode == MODE_READ) {
        printf("Mode: Read\n\n");
        printf("Input file: %s\n", arguments.input_file);
        printf("Header: %s\n", arguments.header);

        // Read input file.
        int width, height;
        png_bytep *row_pointers = read_png_file(png, info, arguments.input_file, arguments.header, &width, &height);
        printf("Read file: %d x %d\n\n", width, height);

        // Read custom chunk
        png_unknown_chunkp custom_chunks;
        int num_unknown_chunks = png_get_unknown_chunks(png, info, &custom_chunks);

        for (int i = 0; i < num_unknown_chunks; i++) {
            if (strcmp((char*)custom_chunks[i].name, arguments.header) == 0) {
                printf("Found chunk '%s': Size %lu\n", arguments.header, custom_chunks[i].size);
                printf("Data: %s\n", (char*)custom_chunks[i].data);
            }
        }

        // Clean up
        png_destroy_read_struct(&png, &info, NULL);
        for (int y = 0; y < height; y++) {
            free(row_pointers[y]);
        }
    }

    return 0;
}
