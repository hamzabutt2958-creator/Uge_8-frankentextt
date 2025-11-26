#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_WORD_COUNT      20000
#define MAX_SUCCESSOR_COUNT (MAX_WORD_COUNT / 2)

// Global buffer med hele bogen
static char *book = NULL;

/// Array of tokens registered so far. Ingen dubletter.
static char *tokens[MAX_WORD_COUNT];
static size_t tokens_size = 0; // antal brugte entries i tokens

/// succs[x] = alle efterfølgere til tokens[x]
static char *succs[MAX_WORD_COUNT][MAX_SUCCESSOR_COUNT];
static size_t succs_sizes[MAX_WORD_COUNT] = {0}; // antal efterfølgere pr. token

/// Læs hele filen ind i en dynamisk buffer, null-termineret.
static char *read_entire_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("Could not open book file");
        exit(EXIT_FAILURE);
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(f);
        exit(EXIT_FAILURE);
    }

    long len = ftell(f);
    if (len < 0) {
        perror("ftell");
        fclose(f);
        exit(EXIT_FAILURE);
    }
    rewind(f);

    char *buffer = malloc((size_t)len + 1);
    if (!buffer) {
        fprintf(stderr, "Out of memory while reading book.\n");
        fclose(f);
        exit(EXIT_FAILURE);
    }

    size_t read = fread(buffer, 1, (size_t)len, f);
    buffer[read] = '\0';
    fclose(f);
    return buffer;
}

/// Overwrites non-printable characters in `book` with a space.
static void replace_non_printable_chars_with_space(void) {
    size_t len = strlen(book);

    for (size_t i = 0; i < len; i++) {
        if (!isprint((unsigned char)book[i])) {
            book[i] = ' ';
        }
    }
}

/// Returns token id if token is known, otherwise creates a new entry and
/// returns the new token id.
static size_t token_id(char *token) {
    for (size_t id = 0; id < tokens_size; ++id) {
        if (strcmp(tokens[id], token) == 0) {
            return id;
        }
    }
    // Ny token
    size_t id = tokens_size;
    tokens[id] = token;
    tokens_size++;
    return id;
}

/// Appends a token to the successors list of a `token`.
static void append_to_succs(char *token, char *succ) {
    size_t id = token_id(token);
    size_t *next_empty_index_ptr = &succs_sizes[id];

    if (*next_empty_index_ptr >= MAX_SUCCESSOR_COUNT) {
        fprintf(stderr, "Successor array full.\n");
        exit(EXIT_FAILURE);
    }

    succs[id][(*next_empty_index_ptr)++] = succ;
}

/// Creates tokens from `str` and fills `tokens` and `succs` arrays.
static void tokenize_and_fill_succs(char *delimiters, char *str) {
    // ============================================================
    // === Tokenize input string and assign token IDs in order. ===
    // ============================================================

    size_t tokenIDs_in_order[MAX_WORD_COUNT];
    size_t order_len = 0;

    char *token = strtok(str, delimiters);
    while (token) {
        if (order_len >= MAX_WORD_COUNT) {
            fprintf(stderr,
                    "Too many tokens (>%d). Increase MAX_WORD_COUNT.\n",
                    (int)MAX_WORD_COUNT);
            exit(EXIT_FAILURE);
        }

        size_t id = token_id(token);
        tokenIDs_in_order[order_len] = id;
        order_len++;

        token = strtok(NULL, delimiters);
    }

    // Hvis der er færre end 2 tokens, ingen efterfølgere
    if (order_len < 2) {
        return;
    }

    // =============================================
    // === Populér successor-tabellen.           ===
    // =============================================

    for (size_t i = 1; i < order_len; i++) {
        size_t previous_id  = tokenIDs_in_order[i - 1];
        size_t successor_id = tokenIDs_in_order[i];

        if (succs_sizes[previous_id] >= MAX_SUCCESSOR_COUNT) {
            // allerede fuld liste → skip
            continue;
        }

        append_to_succs(tokens[previous_id], tokens[successor_id]);
    }
}

/// Returns last character of a string (assumes non-empty).
static char last_char(const char *str) {
    size_t len = strlen(str);
    if (len == 0) return '\0';
    return str[len - 1];
}

/// Returns whether the token ends with `!`, `?` or `.`.
static bool token_ends_a_sentence(const char *token) {
    char c = last_char(token);
    return (c == '!' || c == '?' || c == '.');
}

/// Returns a random `token_id` that corresponds to a `token` that starts with a
/// capital letter.
static size_t random_token_id_that_starts_a_sentence(void) {
    if (tokens_size == 0) {
        fprintf(stderr, "No tokens available.\n");
        exit(EXIT_FAILURE);
    }

    while (1) {
        size_t randomTokenID = (size_t)(rand() % (int)tokens_size);
        if (isupper((unsigned char)tokens[randomTokenID][0])) {
            return randomTokenID;
        }
    }
}

/// Generates a random sentence using tokens, succs and succs_sizes.
static char *generate_sentence(char *sentence, size_t sentence_size) {
    size_t current_token_id = random_token_id_that_starts_a_sentence();
    const char *token = tokens[current_token_id];

    sentence[0] = '\0';

    // første token skal kunne være der
    if (strlen(token) + 1 > sentence_size) {
        fprintf(stderr, "Sentence buffer too small for first token.\n");
        exit(EXIT_FAILURE);
    }
    strcat(sentence, token);
    if (token_ends_a_sentence(token)) {
        return sentence;
    }

    while (1) {
        size_t successor_count = succs_sizes[current_token_id];
        if (successor_count == 0) {
            break; // ingen efterfølgere
        }

        size_t random_successor_index =
            (size_t)(rand() % (int)successor_count);
        const char *successor =
            succs[current_token_id][random_successor_index];

        size_t current_len = strlen(sentence);
        size_t needed = 1 + strlen(successor) + 1; // space + ord + '\0'

        if (current_len + needed > sentence_size) {
            break; // ikke mere plads
        }

        strcat(sentence, " ");
        strcat(sentence, successor);

        if (token_ends_a_sentence(successor)) {
            break;
        }

        current_token_id = token_id((char *)successor);
    }

    return sentence;
}

int main(void) {
    // Læs bogen fra fil (ligger i samme mappe)
    book = read_entire_file("Frankentext.txt");
;
    if (!book) {
        fprintf(stderr, "Failed to read book.\n");
        return EXIT_FAILURE;
    }

    replace_non_printable_chars_with_space();

    char *delimiters = (char *)" \n\r";
    tokenize_and_fill_succs(delimiters, book);

    char sentence[1000];
    srand((unsigned int)time(NULL)); // random hver gang

    // Først: find en sætning der slutter med ?
    do {
        generate_sentence(sentence, sizeof sentence);
    } while (last_char(sentence) != '?');
    puts(sentence);
    puts("");

    // Så: en sætning der slutter med !
    do {
        generate_sentence(sentence, sizeof sentence);
    } while (last_char(sentence) != '!');
    puts(sentence);

    free(book);
    return 0;
}