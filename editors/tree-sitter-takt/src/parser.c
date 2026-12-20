#include "tree_sitter/parser.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define LANGUAGE_VERSION 14
#define STATE_COUNT 94
#define LARGE_STATE_COUNT 4
#define SYMBOL_COUNT 62
#define ALIAS_COUNT 2
#define TOKEN_COUNT 40
#define EXTERNAL_TOKEN_COUNT 0
#define FIELD_COUNT 10
#define MAX_ALIAS_SEQUENCE_LENGTH 5
#define PRODUCTION_ID_COUNT 13

enum ts_symbol_identifiers {
  sym_comment = 1,
  anon_sym_COLON = 2,
  aux_sym_header_token1 = 3,
  anon_sym_title = 4,
  anon_sym_subtitle = 5,
  anon_sym_composer = 6,
  anon_sym_tempo = 7,
  anon_sym_time = 8,
  anon_sym_key = 9,
  anon_sym_clef = 10,
  anon_sym_instrument = 11,
  sym_header_value = 12,
  anon_sym_staff = 13,
  sym_staff_name = 14,
  anon_sym_LPAREN = 15,
  anon_sym_COMMA = 16,
  anon_sym_RPAREN = 17,
  sym_attribute_value = 18,
  anon_sym_COLON_PIPE_COLON = 19,
  anon_sym_COLON_PIPE = 20,
  anon_sym_PIPE_COLON = 21,
  anon_sym_PIPE_RBRACK = 22,
  anon_sym_PIPE_PIPE = 23,
  anon_sym_PIPE = 24,
  anon_sym_AT = 25,
  sym_directive_arg = 26,
  sym_dynamic = 27,
  anon_sym_RBRACE = 28,
  sym_tuplet_open = 29,
  anon_sym_LBRACK = 30,
  anon_sym_RBRACK = 31,
  sym_step = 32,
  sym_accidental = 33,
  sym_octave = 34,
  anon_sym_R = 35,
  anon_sym_r = 36,
  sym_duration = 37,
  sym_tie = 38,
  sym_articulation = 39,
  sym_source_file = 40,
  sym_header = 41,
  sym_header_key = 42,
  sym_staff_declaration = 43,
  sym_staff_attributes = 44,
  sym_staff_attribute = 45,
  sym_barline = 46,
  sym_directive = 47,
  sym_tuplet = 48,
  sym_slur = 49,
  sym_chord = 50,
  sym_chord_note = 51,
  sym_note = 52,
  sym_pitch = 53,
  sym_rest = 54,
  sym_suffix = 55,
  aux_sym_source_file_repeat1 = 56,
  aux_sym_staff_attributes_repeat1 = 57,
  aux_sym_tuplet_repeat1 = 58,
  aux_sym_slur_repeat1 = 59,
  aux_sym_chord_repeat1 = 60,
  aux_sym_chord_repeat2 = 61,
  alias_sym_attribute_key = 62,
  alias_sym_directive_name = 63,
};

static const char * const ts_symbol_names[] = {
  [ts_builtin_sym_end] = "end",
  [sym_comment] = "comment",
  [anon_sym_COLON] = ":",
  [aux_sym_header_token1] = "header_token1",
  [anon_sym_title] = "title",
  [anon_sym_subtitle] = "subtitle",
  [anon_sym_composer] = "composer",
  [anon_sym_tempo] = "tempo",
  [anon_sym_time] = "time",
  [anon_sym_key] = "key",
  [anon_sym_clef] = "clef",
  [anon_sym_instrument] = "instrument",
  [sym_header_value] = "header_value",
  [anon_sym_staff] = "header_key",
  [sym_staff_name] = "staff_name",
  [anon_sym_LPAREN] = "(",
  [anon_sym_COMMA] = ",",
  [anon_sym_RPAREN] = ")",
  [sym_attribute_value] = "attribute_value",
  [anon_sym_COLON_PIPE_COLON] = ":|:",
  [anon_sym_COLON_PIPE] = ":|",
  [anon_sym_PIPE_COLON] = "|:",
  [anon_sym_PIPE_RBRACK] = "|]",
  [anon_sym_PIPE_PIPE] = "||",
  [anon_sym_PIPE] = "|",
  [anon_sym_AT] = "@",
  [sym_directive_arg] = "directive_arg",
  [sym_dynamic] = "dynamic",
  [anon_sym_RBRACE] = "}",
  [sym_tuplet_open] = "tuplet_open",
  [anon_sym_LBRACK] = "[",
  [anon_sym_RBRACK] = "]",
  [sym_step] = "step",
  [sym_accidental] = "accidental",
  [sym_octave] = "octave",
  [anon_sym_R] = "rest_symbol",
  [anon_sym_r] = "rest_symbol",
  [sym_duration] = "duration",
  [sym_tie] = "tie",
  [sym_articulation] = "articulation",
  [sym_source_file] = "source_file",
  [sym_header] = "header",
  [sym_header_key] = "header_key",
  [sym_staff_declaration] = "staff_declaration",
  [sym_staff_attributes] = "staff_attributes",
  [sym_staff_attribute] = "staff_attribute",
  [sym_barline] = "barline",
  [sym_directive] = "directive",
  [sym_tuplet] = "tuplet",
  [sym_slur] = "slur",
  [sym_chord] = "chord",
  [sym_chord_note] = "chord_note",
  [sym_note] = "note",
  [sym_pitch] = "pitch",
  [sym_rest] = "rest",
  [sym_suffix] = "suffix",
  [aux_sym_source_file_repeat1] = "source_file_repeat1",
  [aux_sym_staff_attributes_repeat1] = "staff_attributes_repeat1",
  [aux_sym_tuplet_repeat1] = "tuplet_repeat1",
  [aux_sym_slur_repeat1] = "slur_repeat1",
  [aux_sym_chord_repeat1] = "chord_repeat1",
  [aux_sym_chord_repeat2] = "chord_repeat2",
  [alias_sym_attribute_key] = "attribute_key",
  [alias_sym_directive_name] = "directive_name",
};

static const TSSymbol ts_symbol_map[] = {
  [ts_builtin_sym_end] = ts_builtin_sym_end,
  [sym_comment] = sym_comment,
  [anon_sym_COLON] = anon_sym_COLON,
  [aux_sym_header_token1] = aux_sym_header_token1,
  [anon_sym_title] = anon_sym_title,
  [anon_sym_subtitle] = anon_sym_subtitle,
  [anon_sym_composer] = anon_sym_composer,
  [anon_sym_tempo] = anon_sym_tempo,
  [anon_sym_time] = anon_sym_time,
  [anon_sym_key] = anon_sym_key,
  [anon_sym_clef] = anon_sym_clef,
  [anon_sym_instrument] = anon_sym_instrument,
  [sym_header_value] = sym_header_value,
  [anon_sym_staff] = sym_header_key,
  [sym_staff_name] = sym_staff_name,
  [anon_sym_LPAREN] = anon_sym_LPAREN,
  [anon_sym_COMMA] = anon_sym_COMMA,
  [anon_sym_RPAREN] = anon_sym_RPAREN,
  [sym_attribute_value] = sym_attribute_value,
  [anon_sym_COLON_PIPE_COLON] = anon_sym_COLON_PIPE_COLON,
  [anon_sym_COLON_PIPE] = anon_sym_COLON_PIPE,
  [anon_sym_PIPE_COLON] = anon_sym_PIPE_COLON,
  [anon_sym_PIPE_RBRACK] = anon_sym_PIPE_RBRACK,
  [anon_sym_PIPE_PIPE] = anon_sym_PIPE_PIPE,
  [anon_sym_PIPE] = anon_sym_PIPE,
  [anon_sym_AT] = anon_sym_AT,
  [sym_directive_arg] = sym_directive_arg,
  [sym_dynamic] = sym_dynamic,
  [anon_sym_RBRACE] = anon_sym_RBRACE,
  [sym_tuplet_open] = sym_tuplet_open,
  [anon_sym_LBRACK] = anon_sym_LBRACK,
  [anon_sym_RBRACK] = anon_sym_RBRACK,
  [sym_step] = sym_step,
  [sym_accidental] = sym_accidental,
  [sym_octave] = sym_octave,
  [anon_sym_R] = anon_sym_R,
  [anon_sym_r] = anon_sym_R,
  [sym_duration] = sym_duration,
  [sym_tie] = sym_tie,
  [sym_articulation] = sym_articulation,
  [sym_source_file] = sym_source_file,
  [sym_header] = sym_header,
  [sym_header_key] = sym_header_key,
  [sym_staff_declaration] = sym_staff_declaration,
  [sym_staff_attributes] = sym_staff_attributes,
  [sym_staff_attribute] = sym_staff_attribute,
  [sym_barline] = sym_barline,
  [sym_directive] = sym_directive,
  [sym_tuplet] = sym_tuplet,
  [sym_slur] = sym_slur,
  [sym_chord] = sym_chord,
  [sym_chord_note] = sym_chord_note,
  [sym_note] = sym_note,
  [sym_pitch] = sym_pitch,
  [sym_rest] = sym_rest,
  [sym_suffix] = sym_suffix,
  [aux_sym_source_file_repeat1] = aux_sym_source_file_repeat1,
  [aux_sym_staff_attributes_repeat1] = aux_sym_staff_attributes_repeat1,
  [aux_sym_tuplet_repeat1] = aux_sym_tuplet_repeat1,
  [aux_sym_slur_repeat1] = aux_sym_slur_repeat1,
  [aux_sym_chord_repeat1] = aux_sym_chord_repeat1,
  [aux_sym_chord_repeat2] = aux_sym_chord_repeat2,
  [alias_sym_attribute_key] = alias_sym_attribute_key,
  [alias_sym_directive_name] = alias_sym_directive_name,
};

static const TSSymbolMetadata ts_symbol_metadata[] = {
  [ts_builtin_sym_end] = {
    .visible = false,
    .named = true,
  },
  [sym_comment] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_COLON] = {
    .visible = true,
    .named = false,
  },
  [aux_sym_header_token1] = {
    .visible = false,
    .named = false,
  },
  [anon_sym_title] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_subtitle] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_composer] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_tempo] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_time] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_key] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_clef] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_instrument] = {
    .visible = true,
    .named = false,
  },
  [sym_header_value] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_staff] = {
    .visible = true,
    .named = true,
  },
  [sym_staff_name] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_LPAREN] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_COMMA] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_RPAREN] = {
    .visible = true,
    .named = false,
  },
  [sym_attribute_value] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_COLON_PIPE_COLON] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_COLON_PIPE] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_PIPE_COLON] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_PIPE_RBRACK] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_PIPE_PIPE] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_PIPE] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_AT] = {
    .visible = true,
    .named = false,
  },
  [sym_directive_arg] = {
    .visible = true,
    .named = true,
  },
  [sym_dynamic] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_RBRACE] = {
    .visible = true,
    .named = false,
  },
  [sym_tuplet_open] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_LBRACK] = {
    .visible = true,
    .named = false,
  },
  [anon_sym_RBRACK] = {
    .visible = true,
    .named = false,
  },
  [sym_step] = {
    .visible = true,
    .named = true,
  },
  [sym_accidental] = {
    .visible = true,
    .named = true,
  },
  [sym_octave] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_R] = {
    .visible = true,
    .named = true,
  },
  [anon_sym_r] = {
    .visible = true,
    .named = true,
  },
  [sym_duration] = {
    .visible = true,
    .named = true,
  },
  [sym_tie] = {
    .visible = true,
    .named = true,
  },
  [sym_articulation] = {
    .visible = true,
    .named = true,
  },
  [sym_source_file] = {
    .visible = true,
    .named = true,
  },
  [sym_header] = {
    .visible = true,
    .named = true,
  },
  [sym_header_key] = {
    .visible = true,
    .named = true,
  },
  [sym_staff_declaration] = {
    .visible = true,
    .named = true,
  },
  [sym_staff_attributes] = {
    .visible = true,
    .named = true,
  },
  [sym_staff_attribute] = {
    .visible = true,
    .named = true,
  },
  [sym_barline] = {
    .visible = true,
    .named = true,
  },
  [sym_directive] = {
    .visible = true,
    .named = true,
  },
  [sym_tuplet] = {
    .visible = true,
    .named = true,
  },
  [sym_slur] = {
    .visible = true,
    .named = true,
  },
  [sym_chord] = {
    .visible = true,
    .named = true,
  },
  [sym_chord_note] = {
    .visible = true,
    .named = true,
  },
  [sym_note] = {
    .visible = true,
    .named = true,
  },
  [sym_pitch] = {
    .visible = true,
    .named = true,
  },
  [sym_rest] = {
    .visible = true,
    .named = true,
  },
  [sym_suffix] = {
    .visible = true,
    .named = true,
  },
  [aux_sym_source_file_repeat1] = {
    .visible = false,
    .named = false,
  },
  [aux_sym_staff_attributes_repeat1] = {
    .visible = false,
    .named = false,
  },
  [aux_sym_tuplet_repeat1] = {
    .visible = false,
    .named = false,
  },
  [aux_sym_slur_repeat1] = {
    .visible = false,
    .named = false,
  },
  [aux_sym_chord_repeat1] = {
    .visible = false,
    .named = false,
  },
  [aux_sym_chord_repeat2] = {
    .visible = false,
    .named = false,
  },
  [alias_sym_attribute_key] = {
    .visible = true,
    .named = true,
  },
  [alias_sym_directive_name] = {
    .visible = true,
    .named = true,
  },
};

enum ts_field_identifiers {
  field_accidental = 1,
  field_argument = 2,
  field_key = 3,
  field_keyword = 4,
  field_name = 5,
  field_octave = 6,
  field_open = 7,
  field_step = 8,
  field_symbol = 9,
  field_value = 10,
};

static const char * const ts_field_names[] = {
  [0] = NULL,
  [field_accidental] = "accidental",
  [field_argument] = "argument",
  [field_key] = "key",
  [field_keyword] = "keyword",
  [field_name] = "name",
  [field_octave] = "octave",
  [field_open] = "open",
  [field_step] = "step",
  [field_symbol] = "symbol",
  [field_value] = "value",
};

static const TSFieldMapSlice ts_field_map_slices[PRODUCTION_ID_COUNT] = {
  [1] = {.index = 0, .length = 1},
  [2] = {.index = 1, .length = 1},
  [3] = {.index = 2, .length = 1},
  [4] = {.index = 3, .length = 2},
  [5] = {.index = 5, .length = 2},
  [6] = {.index = 7, .length = 1},
  [7] = {.index = 8, .length = 3},
  [8] = {.index = 11, .length = 1},
  [9] = {.index = 12, .length = 2},
  [10] = {.index = 14, .length = 2},
  [11] = {.index = 16, .length = 2},
  [12] = {.index = 14, .length = 2},
};

static const TSFieldMapEntry ts_field_map_entries[] = {
  [0] =
    {field_step, 0},
  [1] =
    {field_symbol, 0},
  [2] =
    {field_open, 0},
  [3] =
    {field_accidental, 1},
    {field_step, 0},
  [5] =
    {field_octave, 1},
    {field_step, 0},
  [7] =
    {field_keyword, 0},
  [8] =
    {field_accidental, 1},
    {field_octave, 2},
    {field_step, 0},
  [11] =
    {field_key, 0},
  [12] =
    {field_keyword, 0},
    {field_name, 2},
  [14] =
    {field_key, 0},
    {field_value, 2},
  [16] =
    {field_argument, 3},
    {field_name, 1},
};

static const TSSymbol ts_alias_sequences[PRODUCTION_ID_COUNT][MAX_ALIAS_SEQUENCE_LENGTH] = {
  [0] = {0},
  [11] = {
    [1] = alias_sym_directive_name,
  },
  [12] = {
    [0] = alias_sym_attribute_key,
  },
};

static const uint16_t ts_non_terminal_alias_map[] = {
  0,
};

static const TSStateId ts_primary_state_ids[STATE_COUNT] = {
  [0] = 0,
  [1] = 1,
  [2] = 2,
  [3] = 3,
  [4] = 4,
  [5] = 5,
  [6] = 6,
  [7] = 7,
  [8] = 8,
  [9] = 9,
  [10] = 10,
  [11] = 11,
  [12] = 12,
  [13] = 13,
  [14] = 14,
  [15] = 15,
  [16] = 16,
  [17] = 17,
  [18] = 18,
  [19] = 19,
  [20] = 20,
  [21] = 21,
  [22] = 22,
  [23] = 23,
  [24] = 24,
  [25] = 25,
  [26] = 26,
  [27] = 27,
  [28] = 28,
  [29] = 29,
  [30] = 30,
  [31] = 31,
  [32] = 32,
  [33] = 33,
  [34] = 5,
  [35] = 4,
  [36] = 6,
  [37] = 37,
  [38] = 38,
  [39] = 39,
  [40] = 40,
  [41] = 10,
  [42] = 11,
  [43] = 12,
  [44] = 13,
  [45] = 45,
  [46] = 16,
  [47] = 17,
  [48] = 14,
  [49] = 18,
  [50] = 19,
  [51] = 20,
  [52] = 52,
  [53] = 7,
  [54] = 8,
  [55] = 15,
  [56] = 7,
  [57] = 9,
  [58] = 21,
  [59] = 9,
  [60] = 60,
  [61] = 61,
  [62] = 7,
  [63] = 61,
  [64] = 64,
  [65] = 65,
  [66] = 66,
  [67] = 9,
  [68] = 66,
  [69] = 69,
  [70] = 70,
  [71] = 71,
  [72] = 72,
  [73] = 73,
  [74] = 74,
  [75] = 75,
  [76] = 76,
  [77] = 77,
  [78] = 78,
  [79] = 79,
  [80] = 80,
  [81] = 81,
  [82] = 82,
  [83] = 83,
  [84] = 84,
  [85] = 85,
  [86] = 86,
  [87] = 87,
  [88] = 88,
  [89] = 89,
  [90] = 90,
  [91] = 91,
  [92] = 92,
  [93] = 93,
};

static bool ts_lex(TSLexer *lexer, TSStateId state) {
  START_LEXER();
  eof = lexer->eof(lexer);
  switch (state) {
    case 0:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '#', 110,
        '(', 86,
        ')', 88,
        ',', 87,
        '.', 119,
        '/', 13,
        '9', 17,
        ':', 69,
        '=', 109,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'b', 111,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
        '}', 103,
        '~', 120,
        '!', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(62);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(113);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 1:
      if (lookahead == '\n') ADVANCE(70);
      if (lookahead == '\r') ADVANCE(84);
      if (lookahead == '(') ADVANCE(86);
      if (lookahead == '/') ADVANCE(12);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(84);
      if (lookahead != 0) ADVANCE(85);
      END_STATE();
    case 2:
      if (lookahead == '\n') ADVANCE(71);
      if (lookahead == '\r') ADVANCE(2);
      if (lookahead == '(') ADVANCE(86);
      if (lookahead == '/') ADVANCE(12);
      if (lookahead == '\t' ||
          lookahead == ' ') SKIP(2);
      END_STATE();
    case 3:
      if (lookahead == '\n') SKIP(3);
      if (lookahead == '/') ADVANCE(98);
      if (lookahead == '\t' ||
          lookahead == '\r' ||
          lookahead == ' ') ADVANCE(97);
      if (lookahead != 0 &&
          lookahead != ')') ADVANCE(99);
      END_STATE();
    case 4:
      if (lookahead == '\n') ADVANCE(72);
      if (lookahead == '\r') ADVANCE(81);
      if (lookahead == '/') ADVANCE(14);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(81);
      if (lookahead != 0) ADVANCE(82);
      END_STATE();
    case 5:
      ADVANCE_MAP(
        '#', 110,
        '(', 86,
        '.', 119,
        '/', 13,
        '=', 109,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'b', 111,
        'r', 115,
        '}', 103,
        '~', 120,
        '!', 121,
        '@', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(10);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(112);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 6:
      ADVANCE_MAP(
        '#', 110,
        ')', 88,
        '.', 119,
        '/', 13,
        '9', 17,
        '=', 109,
        'R', 114,
        '[', 105,
        '\\', 28,
        'b', 111,
        'r', 115,
        '~', 120,
        '!', 121,
        '@', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(11);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(113);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 7:
      ADVANCE_MAP(
        '(', 86,
        ')', 88,
        '.', 119,
        '/', 13,
        '9', 17,
        'R', 114,
        '[', 105,
        '\\', 28,
        'r', 115,
        '}', 103,
        '~', 120,
        '!', 121,
        '@', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(8);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(113);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 8:
      ADVANCE_MAP(
        '(', 86,
        ')', 88,
        '/', 12,
        'R', 114,
        '[', 105,
        '\\', 28,
        'r', 115,
        '}', 103,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(8);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 9:
      ADVANCE_MAP(
        '(', 86,
        '.', 119,
        '/', 13,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'r', 115,
        '}', 103,
        '~', 120,
        '!', 121,
        '@', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(10);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(112);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 10:
      ADVANCE_MAP(
        '(', 86,
        '/', 12,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'r', 115,
        '}', 103,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(10);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 11:
      if (lookahead == ')') ADVANCE(88);
      if (lookahead == '/') ADVANCE(12);
      if (lookahead == 'R') ADVANCE(114);
      if (lookahead == '[') ADVANCE(105);
      if (lookahead == '\\') ADVANCE(28);
      if (lookahead == 'r') ADVANCE(115);
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(11);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 12:
      if (lookahead == '/') ADVANCE(68);
      END_STATE();
    case 13:
      if (lookahead == '/') ADVANCE(68);
      if (lookahead == '1') ADVANCE(118);
      if (lookahead == '3') ADVANCE(16);
      if (('2' <= lookahead && lookahead <= '4') ||
          lookahead == '8') ADVANCE(117);
      END_STATE();
    case 14:
      if (lookahead == '/') ADVANCE(68);
      if (lookahead != 0 &&
          lookahead != '\n') ADVANCE(82);
      END_STATE();
    case 15:
      if (lookahead == '/') ADVANCE(12);
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(15);
      if (lookahead == '#' ||
          lookahead == '+' ||
          lookahead == '-' ||
          ('0' <= lookahead && lookahead <= '9') ||
          ('A' <= lookahead && lookahead <= 'Z') ||
          lookahead == '_' ||
          ('a' <= lookahead && lookahead <= 'z')) ADVANCE(89);
      END_STATE();
    case 16:
      if (lookahead == '2') ADVANCE(117);
      END_STATE();
    case 17:
      if (lookahead == ':') ADVANCE(59);
      if (lookahead == '{') ADVANCE(104);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      END_STATE();
    case 18:
      if (lookahead == 'a') ADVANCE(31);
      END_STATE();
    case 19:
      if (lookahead == 'b') ADVANCE(51);
      END_STATE();
    case 20:
      if (lookahead == 'e') ADVANCE(55);
      END_STATE();
    case 21:
      if (lookahead == 'e') ADVANCE(29);
      END_STATE();
    case 22:
      if (lookahead == 'e') ADVANCE(77);
      END_STATE();
    case 23:
      if (lookahead == 'e') ADVANCE(73);
      END_STATE();
    case 24:
      if (lookahead == 'e') ADVANCE(74);
      END_STATE();
    case 25:
      if (lookahead == 'e') ADVANCE(40);
      END_STATE();
    case 26:
      if (lookahead == 'e') ADVANCE(46);
      END_STATE();
    case 27:
      if (lookahead == 'e') ADVANCE(38);
      if (lookahead == 'i') ADVANCE(36);
      END_STATE();
    case 28:
      if (lookahead == 'f') ADVANCE(101);
      if (lookahead == 'm') ADVANCE(58);
      if (lookahead == 'p') ADVANCE(102);
      END_STATE();
    case 29:
      if (lookahead == 'f') ADVANCE(79);
      END_STATE();
    case 30:
      if (lookahead == 'f') ADVANCE(83);
      END_STATE();
    case 31:
      if (lookahead == 'f') ADVANCE(30);
      END_STATE();
    case 32:
      if (lookahead == 'i') ADVANCE(53);
      END_STATE();
    case 33:
      if (lookahead == 'l') ADVANCE(23);
      END_STATE();
    case 34:
      if (lookahead == 'l') ADVANCE(24);
      END_STATE();
    case 35:
      if (lookahead == 'm') ADVANCE(43);
      END_STATE();
    case 36:
      if (lookahead == 'm') ADVANCE(22);
      if (lookahead == 't') ADVANCE(33);
      END_STATE();
    case 37:
      if (lookahead == 'm') ADVANCE(25);
      END_STATE();
    case 38:
      if (lookahead == 'm') ADVANCE(44);
      END_STATE();
    case 39:
      if (lookahead == 'n') ADVANCE(47);
      END_STATE();
    case 40:
      if (lookahead == 'n') ADVANCE(52);
      END_STATE();
    case 41:
      if (lookahead == 'o') ADVANCE(76);
      END_STATE();
    case 42:
      if (lookahead == 'o') ADVANCE(48);
      END_STATE();
    case 43:
      if (lookahead == 'p') ADVANCE(42);
      END_STATE();
    case 44:
      if (lookahead == 'p') ADVANCE(41);
      END_STATE();
    case 45:
      if (lookahead == 'r') ADVANCE(54);
      END_STATE();
    case 46:
      if (lookahead == 'r') ADVANCE(75);
      END_STATE();
    case 47:
      if (lookahead == 's') ADVANCE(50);
      END_STATE();
    case 48:
      if (lookahead == 's') ADVANCE(26);
      END_STATE();
    case 49:
      if (lookahead == 't') ADVANCE(18);
      if (lookahead == 'u') ADVANCE(19);
      END_STATE();
    case 50:
      if (lookahead == 't') ADVANCE(45);
      END_STATE();
    case 51:
      if (lookahead == 't') ADVANCE(32);
      END_STATE();
    case 52:
      if (lookahead == 't') ADVANCE(80);
      END_STATE();
    case 53:
      if (lookahead == 't') ADVANCE(34);
      END_STATE();
    case 54:
      if (lookahead == 'u') ADVANCE(37);
      END_STATE();
    case 55:
      if (lookahead == 'y') ADVANCE(78);
      END_STATE();
    case 56:
      if (lookahead == '{') ADVANCE(104);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(56);
      END_STATE();
    case 57:
      if (lookahead == '|') ADVANCE(91);
      END_STATE();
    case 58:
      if (lookahead == 'f' ||
          lookahead == 'p') ADVANCE(100);
      END_STATE();
    case 59:
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(56);
      END_STATE();
    case 60:
      if (lookahead != 0 &&
          lookahead != '\n' &&
          lookahead != '/') ADVANCE(82);
      END_STATE();
    case 61:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '#', 110,
        '(', 86,
        '.', 119,
        '/', 13,
        '9', 17,
        ':', 57,
        '=', 109,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        'b', 111,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
        '~', 120,
        '!', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(65);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(113);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 62:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '(', 86,
        ')', 88,
        ',', 87,
        '/', 12,
        ':', 69,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
        '}', 103,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(62);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 63:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '(', 86,
        ')', 88,
        '.', 119,
        '/', 13,
        '9', 17,
        ':', 57,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
        '}', 103,
        '~', 120,
        '!', 121,
        '^', 121,
        '_', 121,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(64);
      if (('0' <= lookahead && lookahead <= '8')) ADVANCE(113);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 64:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '(', 86,
        ')', 88,
        '/', 12,
        ':', 57,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        ']', 106,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
        '}', 103,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(64);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 65:
      if (eof) ADVANCE(66);
      ADVANCE_MAP(
        '(', 86,
        '/', 12,
        ':', 57,
        '@', 96,
        'R', 114,
        '[', 105,
        '\\', 28,
        'c', 108,
        'i', 39,
        'k', 20,
        'r', 115,
        's', 49,
        't', 27,
        '|', 95,
      );
      if (lookahead == '\t' ||
          lookahead == '\n' ||
          lookahead == '\r' ||
          lookahead == ' ') SKIP(65);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      if (('A' <= lookahead && lookahead <= 'G') ||
          ('a' <= lookahead && lookahead <= 'g')) ADVANCE(107);
      END_STATE();
    case 66:
      ACCEPT_TOKEN(ts_builtin_sym_end);
      END_STATE();
    case 67:
      ACCEPT_TOKEN(sym_comment);
      if (lookahead == ')') ADVANCE(68);
      if (lookahead != 0 &&
          lookahead != '\n') ADVANCE(67);
      END_STATE();
    case 68:
      ACCEPT_TOKEN(sym_comment);
      if (lookahead != 0 &&
          lookahead != '\n') ADVANCE(68);
      END_STATE();
    case 69:
      ACCEPT_TOKEN(anon_sym_COLON);
      END_STATE();
    case 70:
      ACCEPT_TOKEN(aux_sym_header_token1);
      if (lookahead == '\n') ADVANCE(70);
      if (lookahead == '\r') ADVANCE(84);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(84);
      END_STATE();
    case 71:
      ACCEPT_TOKEN(aux_sym_header_token1);
      if (lookahead == '\n') ADVANCE(71);
      if (lookahead == '\r') ADVANCE(2);
      END_STATE();
    case 72:
      ACCEPT_TOKEN(aux_sym_header_token1);
      if (lookahead == '\n') ADVANCE(72);
      if (lookahead == '\r') ADVANCE(81);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(81);
      END_STATE();
    case 73:
      ACCEPT_TOKEN(anon_sym_title);
      END_STATE();
    case 74:
      ACCEPT_TOKEN(anon_sym_subtitle);
      END_STATE();
    case 75:
      ACCEPT_TOKEN(anon_sym_composer);
      END_STATE();
    case 76:
      ACCEPT_TOKEN(anon_sym_tempo);
      END_STATE();
    case 77:
      ACCEPT_TOKEN(anon_sym_time);
      END_STATE();
    case 78:
      ACCEPT_TOKEN(anon_sym_key);
      END_STATE();
    case 79:
      ACCEPT_TOKEN(anon_sym_clef);
      END_STATE();
    case 80:
      ACCEPT_TOKEN(anon_sym_instrument);
      END_STATE();
    case 81:
      ACCEPT_TOKEN(sym_header_value);
      if (lookahead == '\n') ADVANCE(72);
      if (lookahead == '\r') ADVANCE(81);
      if (lookahead == '/') ADVANCE(14);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(81);
      if (lookahead != 0) ADVANCE(82);
      END_STATE();
    case 82:
      ACCEPT_TOKEN(sym_header_value);
      if (lookahead == '/') ADVANCE(60);
      if (lookahead != 0 &&
          lookahead != '\n') ADVANCE(82);
      END_STATE();
    case 83:
      ACCEPT_TOKEN(anon_sym_staff);
      END_STATE();
    case 84:
      ACCEPT_TOKEN(sym_staff_name);
      if (lookahead == '\n') ADVANCE(70);
      if (lookahead == '\r') ADVANCE(84);
      if (lookahead == '(') ADVANCE(86);
      if (lookahead == '/') ADVANCE(12);
      if (lookahead == '\t' ||
          lookahead == ' ') ADVANCE(84);
      if (lookahead != 0) ADVANCE(85);
      END_STATE();
    case 85:
      ACCEPT_TOKEN(sym_staff_name);
      if (lookahead != 0 &&
          lookahead != '\n' &&
          lookahead != '(' &&
          lookahead != '/') ADVANCE(85);
      END_STATE();
    case 86:
      ACCEPT_TOKEN(anon_sym_LPAREN);
      END_STATE();
    case 87:
      ACCEPT_TOKEN(anon_sym_COMMA);
      END_STATE();
    case 88:
      ACCEPT_TOKEN(anon_sym_RPAREN);
      END_STATE();
    case 89:
      ACCEPT_TOKEN(sym_attribute_value);
      if (lookahead == '#' ||
          lookahead == '+' ||
          lookahead == '-' ||
          ('0' <= lookahead && lookahead <= '9') ||
          ('A' <= lookahead && lookahead <= 'Z') ||
          lookahead == '_' ||
          ('a' <= lookahead && lookahead <= 'z')) ADVANCE(89);
      END_STATE();
    case 90:
      ACCEPT_TOKEN(anon_sym_COLON_PIPE_COLON);
      END_STATE();
    case 91:
      ACCEPT_TOKEN(anon_sym_COLON_PIPE);
      if (lookahead == ':') ADVANCE(90);
      END_STATE();
    case 92:
      ACCEPT_TOKEN(anon_sym_PIPE_COLON);
      END_STATE();
    case 93:
      ACCEPT_TOKEN(anon_sym_PIPE_RBRACK);
      END_STATE();
    case 94:
      ACCEPT_TOKEN(anon_sym_PIPE_PIPE);
      END_STATE();
    case 95:
      ACCEPT_TOKEN(anon_sym_PIPE);
      if (lookahead == ':') ADVANCE(92);
      if (lookahead == ']') ADVANCE(93);
      if (lookahead == '|') ADVANCE(94);
      END_STATE();
    case 96:
      ACCEPT_TOKEN(anon_sym_AT);
      END_STATE();
    case 97:
      ACCEPT_TOKEN(sym_directive_arg);
      if (lookahead == '/') ADVANCE(98);
      if (lookahead == '\t' ||
          lookahead == '\r' ||
          lookahead == ' ') ADVANCE(97);
      if (lookahead != 0 &&
          lookahead != '\t' &&
          lookahead != '\n' &&
          lookahead != ')') ADVANCE(99);
      END_STATE();
    case 98:
      ACCEPT_TOKEN(sym_directive_arg);
      if (lookahead == '/') ADVANCE(67);
      if (lookahead != 0 &&
          lookahead != '\n' &&
          lookahead != ')') ADVANCE(99);
      END_STATE();
    case 99:
      ACCEPT_TOKEN(sym_directive_arg);
      if (lookahead != 0 &&
          lookahead != '\n' &&
          lookahead != ')') ADVANCE(99);
      END_STATE();
    case 100:
      ACCEPT_TOKEN(sym_dynamic);
      END_STATE();
    case 101:
      ACCEPT_TOKEN(sym_dynamic);
      if (lookahead == 'f') ADVANCE(100);
      END_STATE();
    case 102:
      ACCEPT_TOKEN(sym_dynamic);
      if (lookahead == 'p') ADVANCE(100);
      END_STATE();
    case 103:
      ACCEPT_TOKEN(anon_sym_RBRACE);
      END_STATE();
    case 104:
      ACCEPT_TOKEN(sym_tuplet_open);
      END_STATE();
    case 105:
      ACCEPT_TOKEN(anon_sym_LBRACK);
      END_STATE();
    case 106:
      ACCEPT_TOKEN(anon_sym_RBRACK);
      END_STATE();
    case 107:
      ACCEPT_TOKEN(sym_step);
      END_STATE();
    case 108:
      ACCEPT_TOKEN(sym_step);
      if (lookahead == 'l') ADVANCE(21);
      if (lookahead == 'o') ADVANCE(35);
      END_STATE();
    case 109:
      ACCEPT_TOKEN(sym_accidental);
      END_STATE();
    case 110:
      ACCEPT_TOKEN(sym_accidental);
      if (lookahead == '#') ADVANCE(109);
      END_STATE();
    case 111:
      ACCEPT_TOKEN(sym_accidental);
      if (lookahead == 'b') ADVANCE(109);
      END_STATE();
    case 112:
      ACCEPT_TOKEN(sym_octave);
      END_STATE();
    case 113:
      ACCEPT_TOKEN(sym_octave);
      if (lookahead == ':') ADVANCE(59);
      if (lookahead == '{') ADVANCE(104);
      if (('0' <= lookahead && lookahead <= '9')) ADVANCE(17);
      END_STATE();
    case 114:
      ACCEPT_TOKEN(anon_sym_R);
      END_STATE();
    case 115:
      ACCEPT_TOKEN(anon_sym_r);
      END_STATE();
    case 116:
      ACCEPT_TOKEN(sym_duration);
      END_STATE();
    case 117:
      ACCEPT_TOKEN(sym_duration);
      if (lookahead == '.') ADVANCE(119);
      END_STATE();
    case 118:
      ACCEPT_TOKEN(sym_duration);
      if (lookahead == '.') ADVANCE(119);
      if (lookahead == '6') ADVANCE(117);
      END_STATE();
    case 119:
      ACCEPT_TOKEN(sym_duration);
      if (lookahead == '.') ADVANCE(116);
      END_STATE();
    case 120:
      ACCEPT_TOKEN(sym_tie);
      END_STATE();
    case 121:
      ACCEPT_TOKEN(sym_articulation);
      END_STATE();
    default:
      return false;
  }
}

static const TSLexMode ts_lex_modes[STATE_COUNT] = {
  [0] = {.lex_state = 0},
  [1] = {.lex_state = 63},
  [2] = {.lex_state = 63},
  [3] = {.lex_state = 63},
  [4] = {.lex_state = 63},
  [5] = {.lex_state = 63},
  [6] = {.lex_state = 63},
  [7] = {.lex_state = 61},
  [8] = {.lex_state = 63},
  [9] = {.lex_state = 63},
  [10] = {.lex_state = 63},
  [11] = {.lex_state = 63},
  [12] = {.lex_state = 63},
  [13] = {.lex_state = 63},
  [14] = {.lex_state = 63},
  [15] = {.lex_state = 63},
  [16] = {.lex_state = 63},
  [17] = {.lex_state = 63},
  [18] = {.lex_state = 63},
  [19] = {.lex_state = 63},
  [20] = {.lex_state = 63},
  [21] = {.lex_state = 63},
  [22] = {.lex_state = 63},
  [23] = {.lex_state = 63},
  [24] = {.lex_state = 63},
  [25] = {.lex_state = 63},
  [26] = {.lex_state = 63},
  [27] = {.lex_state = 63},
  [28] = {.lex_state = 63},
  [29] = {.lex_state = 63},
  [30] = {.lex_state = 63},
  [31] = {.lex_state = 63},
  [32] = {.lex_state = 63},
  [33] = {.lex_state = 63},
  [34] = {.lex_state = 7},
  [35] = {.lex_state = 7},
  [36] = {.lex_state = 7},
  [37] = {.lex_state = 63},
  [38] = {.lex_state = 63},
  [39] = {.lex_state = 63},
  [40] = {.lex_state = 63},
  [41] = {.lex_state = 7},
  [42] = {.lex_state = 7},
  [43] = {.lex_state = 7},
  [44] = {.lex_state = 7},
  [45] = {.lex_state = 63},
  [46] = {.lex_state = 7},
  [47] = {.lex_state = 7},
  [48] = {.lex_state = 7},
  [49] = {.lex_state = 7},
  [50] = {.lex_state = 7},
  [51] = {.lex_state = 7},
  [52] = {.lex_state = 63},
  [53] = {.lex_state = 6},
  [54] = {.lex_state = 7},
  [55] = {.lex_state = 7},
  [56] = {.lex_state = 5},
  [57] = {.lex_state = 7},
  [58] = {.lex_state = 7},
  [59] = {.lex_state = 9},
  [60] = {.lex_state = 63},
  [61] = {.lex_state = 63},
  [62] = {.lex_state = 5},
  [63] = {.lex_state = 63},
  [64] = {.lex_state = 0},
  [65] = {.lex_state = 1},
  [66] = {.lex_state = 63},
  [67] = {.lex_state = 9},
  [68] = {.lex_state = 63},
  [69] = {.lex_state = 0},
  [70] = {.lex_state = 2},
  [71] = {.lex_state = 63},
  [72] = {.lex_state = 0},
  [73] = {.lex_state = 0},
  [74] = {.lex_state = 0},
  [75] = {.lex_state = 0},
  [76] = {.lex_state = 0},
  [77] = {.lex_state = 63},
  [78] = {.lex_state = 0},
  [79] = {.lex_state = 4},
  [80] = {.lex_state = 15},
  [81] = {.lex_state = 2},
  [82] = {.lex_state = 0},
  [83] = {.lex_state = 3},
  [84] = {.lex_state = 2},
  [85] = {.lex_state = 0},
  [86] = {.lex_state = 0},
  [87] = {.lex_state = 2},
  [88] = {.lex_state = 2},
  [89] = {.lex_state = 0},
  [90] = {.lex_state = 0},
  [91] = {.lex_state = 0},
  [92] = {.lex_state = 2},
  [93] = {.lex_state = 0},
};

static const uint16_t ts_parse_table[LARGE_STATE_COUNT][SYMBOL_COUNT] = {
  [0] = {
    [ts_builtin_sym_end] = ACTIONS(1),
    [sym_comment] = ACTIONS(3),
    [anon_sym_COLON] = ACTIONS(1),
    [anon_sym_title] = ACTIONS(1),
    [anon_sym_subtitle] = ACTIONS(1),
    [anon_sym_composer] = ACTIONS(1),
    [anon_sym_tempo] = ACTIONS(1),
    [anon_sym_time] = ACTIONS(1),
    [anon_sym_key] = ACTIONS(1),
    [anon_sym_clef] = ACTIONS(1),
    [anon_sym_instrument] = ACTIONS(1),
    [anon_sym_staff] = ACTIONS(1),
    [anon_sym_LPAREN] = ACTIONS(1),
    [anon_sym_COMMA] = ACTIONS(1),
    [anon_sym_RPAREN] = ACTIONS(1),
    [anon_sym_PIPE_COLON] = ACTIONS(1),
    [anon_sym_PIPE_RBRACK] = ACTIONS(1),
    [anon_sym_PIPE_PIPE] = ACTIONS(1),
    [anon_sym_PIPE] = ACTIONS(1),
    [anon_sym_AT] = ACTIONS(1),
    [sym_dynamic] = ACTIONS(1),
    [anon_sym_RBRACE] = ACTIONS(1),
    [sym_tuplet_open] = ACTIONS(1),
    [anon_sym_LBRACK] = ACTIONS(1),
    [anon_sym_RBRACK] = ACTIONS(1),
    [sym_step] = ACTIONS(1),
    [sym_accidental] = ACTIONS(1),
    [sym_octave] = ACTIONS(1),
    [anon_sym_R] = ACTIONS(1),
    [anon_sym_r] = ACTIONS(1),
    [sym_duration] = ACTIONS(1),
    [sym_tie] = ACTIONS(1),
    [sym_articulation] = ACTIONS(1),
  },
  [1] = {
    [sym_source_file] = STATE(90),
    [sym_header] = STATE(3),
    [sym_header_key] = STATE(91),
    [sym_staff_declaration] = STATE(3),
    [sym_barline] = STATE(3),
    [sym_directive] = STATE(3),
    [sym_tuplet] = STATE(3),
    [sym_slur] = STATE(3),
    [sym_chord] = STATE(3),
    [sym_note] = STATE(3),
    [sym_pitch] = STATE(4),
    [sym_rest] = STATE(3),
    [aux_sym_source_file_repeat1] = STATE(3),
    [ts_builtin_sym_end] = ACTIONS(5),
    [sym_comment] = ACTIONS(3),
    [anon_sym_title] = ACTIONS(7),
    [anon_sym_subtitle] = ACTIONS(7),
    [anon_sym_composer] = ACTIONS(7),
    [anon_sym_tempo] = ACTIONS(7),
    [anon_sym_time] = ACTIONS(7),
    [anon_sym_key] = ACTIONS(7),
    [anon_sym_clef] = ACTIONS(7),
    [anon_sym_instrument] = ACTIONS(7),
    [anon_sym_staff] = ACTIONS(9),
    [anon_sym_LPAREN] = ACTIONS(11),
    [anon_sym_COLON_PIPE_COLON] = ACTIONS(13),
    [anon_sym_COLON_PIPE] = ACTIONS(15),
    [anon_sym_PIPE_COLON] = ACTIONS(13),
    [anon_sym_PIPE_RBRACK] = ACTIONS(13),
    [anon_sym_PIPE_PIPE] = ACTIONS(13),
    [anon_sym_PIPE] = ACTIONS(15),
    [anon_sym_AT] = ACTIONS(17),
    [sym_dynamic] = ACTIONS(19),
    [sym_tuplet_open] = ACTIONS(21),
    [anon_sym_LBRACK] = ACTIONS(23),
    [sym_step] = ACTIONS(25),
    [anon_sym_R] = ACTIONS(27),
    [anon_sym_r] = ACTIONS(27),
  },
  [2] = {
    [sym_header] = STATE(2),
    [sym_header_key] = STATE(91),
    [sym_staff_declaration] = STATE(2),
    [sym_barline] = STATE(2),
    [sym_directive] = STATE(2),
    [sym_tuplet] = STATE(2),
    [sym_slur] = STATE(2),
    [sym_chord] = STATE(2),
    [sym_note] = STATE(2),
    [sym_pitch] = STATE(4),
    [sym_rest] = STATE(2),
    [aux_sym_source_file_repeat1] = STATE(2),
    [ts_builtin_sym_end] = ACTIONS(29),
    [sym_comment] = ACTIONS(3),
    [anon_sym_title] = ACTIONS(31),
    [anon_sym_subtitle] = ACTIONS(31),
    [anon_sym_composer] = ACTIONS(31),
    [anon_sym_tempo] = ACTIONS(31),
    [anon_sym_time] = ACTIONS(31),
    [anon_sym_key] = ACTIONS(31),
    [anon_sym_clef] = ACTIONS(31),
    [anon_sym_instrument] = ACTIONS(31),
    [anon_sym_staff] = ACTIONS(34),
    [anon_sym_LPAREN] = ACTIONS(37),
    [anon_sym_COLON_PIPE_COLON] = ACTIONS(40),
    [anon_sym_COLON_PIPE] = ACTIONS(43),
    [anon_sym_PIPE_COLON] = ACTIONS(40),
    [anon_sym_PIPE_RBRACK] = ACTIONS(40),
    [anon_sym_PIPE_PIPE] = ACTIONS(40),
    [anon_sym_PIPE] = ACTIONS(43),
    [anon_sym_AT] = ACTIONS(46),
    [sym_dynamic] = ACTIONS(49),
    [sym_tuplet_open] = ACTIONS(52),
    [anon_sym_LBRACK] = ACTIONS(55),
    [sym_step] = ACTIONS(58),
    [anon_sym_R] = ACTIONS(61),
    [anon_sym_r] = ACTIONS(61),
  },
  [3] = {
    [sym_header] = STATE(2),
    [sym_header_key] = STATE(91),
    [sym_staff_declaration] = STATE(2),
    [sym_barline] = STATE(2),
    [sym_directive] = STATE(2),
    [sym_tuplet] = STATE(2),
    [sym_slur] = STATE(2),
    [sym_chord] = STATE(2),
    [sym_note] = STATE(2),
    [sym_pitch] = STATE(4),
    [sym_rest] = STATE(2),
    [aux_sym_source_file_repeat1] = STATE(2),
    [ts_builtin_sym_end] = ACTIONS(64),
    [sym_comment] = ACTIONS(3),
    [anon_sym_title] = ACTIONS(7),
    [anon_sym_subtitle] = ACTIONS(7),
    [anon_sym_composer] = ACTIONS(7),
    [anon_sym_tempo] = ACTIONS(7),
    [anon_sym_time] = ACTIONS(7),
    [anon_sym_key] = ACTIONS(7),
    [anon_sym_clef] = ACTIONS(7),
    [anon_sym_instrument] = ACTIONS(7),
    [anon_sym_staff] = ACTIONS(9),
    [anon_sym_LPAREN] = ACTIONS(11),
    [anon_sym_COLON_PIPE_COLON] = ACTIONS(13),
    [anon_sym_COLON_PIPE] = ACTIONS(15),
    [anon_sym_PIPE_COLON] = ACTIONS(13),
    [anon_sym_PIPE_RBRACK] = ACTIONS(13),
    [anon_sym_PIPE_PIPE] = ACTIONS(13),
    [anon_sym_PIPE] = ACTIONS(15),
    [anon_sym_AT] = ACTIONS(17),
    [sym_dynamic] = ACTIONS(66),
    [sym_tuplet_open] = ACTIONS(21),
    [anon_sym_LBRACK] = ACTIONS(23),
    [sym_step] = ACTIONS(25),
    [anon_sym_R] = ACTIONS(27),
    [anon_sym_r] = ACTIONS(27),
  },
};

static const uint16_t ts_small_parse_table[] = {
  [0] = 7,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(72), 1,
      sym_duration,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(13), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(70), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(68), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [45] = 7,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    ACTIONS(82), 1,
      sym_duration,
    STATE(11), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(80), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(78), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [90] = 7,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    ACTIONS(88), 1,
      sym_duration,
    STATE(19), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(86), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(84), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [135] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(94), 1,
      sym_accidental,
    ACTIONS(96), 1,
      sym_octave,
    ACTIONS(92), 4,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
      sym_articulation,
    ACTIONS(90), 23,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
  [176] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(100), 4,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
      sym_articulation,
    ACTIONS(98), 24,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_RBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
  [212] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(106), 1,
      sym_octave,
    ACTIONS(104), 4,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
      sym_articulation,
    ACTIONS(102), 23,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
  [250] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(16), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(110), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(108), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [292] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(110), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(108), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [334] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(14), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(114), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(112), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [376] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(114), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(112), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [418] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(118), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(116), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [460] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(122), 4,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
      sym_articulation,
    ACTIONS(120), 24,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_RBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
  [496] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(126), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(124), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [538] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(132), 1,
      sym_tie,
    ACTIONS(135), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(130), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(128), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [580] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(20), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(140), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(138), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [622] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(140), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(138), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [664] = 6,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(74), 1,
      sym_tie,
    ACTIONS(76), 1,
      sym_articulation,
    STATE(17), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(144), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(142), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [706] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(148), 4,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
      sym_articulation,
    ACTIONS(146), 22,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_tie,
  [740] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(152), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(150), 22,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [773] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(156), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(154), 22,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [806] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(160), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(158), 22,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [839] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(164), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(162), 22,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [872] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(168), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(166), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [904] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(172), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(170), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [936] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(176), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(174), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [968] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(180), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(178), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [1000] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(184), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(182), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [1032] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(188), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(186), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [1064] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(192), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(190), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [1096] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(196), 3,
      anon_sym_COLON_PIPE,
      anon_sym_PIPE,
      sym_step,
    ACTIONS(194), 21,
      ts_builtin_sym_end,
      anon_sym_title,
      anon_sym_subtitle,
      anon_sym_composer,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
      anon_sym_instrument,
      anon_sym_staff,
      anon_sym_LPAREN,
      anon_sym_COLON_PIPE_COLON,
      anon_sym_PIPE_COLON,
      anon_sym_PIPE_RBRACK,
      anon_sym_PIPE_PIPE,
      anon_sym_AT,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
  [1128] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(198), 1,
      sym_duration,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(42), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(78), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1154] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(202), 1,
      sym_duration,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(44), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(68), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1180] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(204), 1,
      sym_duration,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(50), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(84), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1206] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(11), 1,
      anon_sym_LPAREN,
    ACTIONS(206), 1,
      sym_dynamic,
    ACTIONS(208), 1,
      anon_sym_RBRACE,
    ACTIONS(210), 1,
      anon_sym_LBRACK,
    ACTIONS(212), 1,
      sym_step,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(214), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(40), 5,
      sym_slur,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_tuplet_repeat1,
  [1239] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(216), 1,
      anon_sym_LPAREN,
    ACTIONS(219), 1,
      sym_dynamic,
    ACTIONS(222), 1,
      anon_sym_RBRACE,
    ACTIONS(224), 1,
      anon_sym_LBRACK,
    ACTIONS(227), 1,
      sym_step,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(230), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(38), 5,
      sym_slur,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_tuplet_repeat1,
  [1272] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(21), 1,
      sym_tuplet_open,
    ACTIONS(210), 1,
      anon_sym_LBRACK,
    ACTIONS(233), 1,
      anon_sym_RPAREN,
    ACTIONS(235), 1,
      sym_dynamic,
    ACTIONS(237), 1,
      sym_step,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(214), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(45), 5,
      sym_tuplet,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_slur_repeat1,
  [1305] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(11), 1,
      anon_sym_LPAREN,
    ACTIONS(210), 1,
      anon_sym_LBRACK,
    ACTIONS(212), 1,
      sym_step,
    ACTIONS(239), 1,
      sym_dynamic,
    ACTIONS(241), 1,
      anon_sym_RBRACE,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(214), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(38), 5,
      sym_slur,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_tuplet_repeat1,
  [1338] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(46), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(108), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1361] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(108), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1384] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(48), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(112), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1407] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(112), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1430] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(243), 1,
      anon_sym_RPAREN,
    ACTIONS(245), 1,
      sym_dynamic,
    ACTIONS(248), 1,
      sym_tuplet_open,
    ACTIONS(251), 1,
      anon_sym_LBRACK,
    ACTIONS(254), 1,
      sym_step,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(257), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(45), 5,
      sym_tuplet,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_slur_repeat1,
  [1463] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(124), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1486] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(260), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(128), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1509] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(116), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1532] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(51), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(138), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1555] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(138), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1578] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(200), 2,
      sym_tie,
      sym_articulation,
    STATE(47), 2,
      sym_suffix,
      aux_sym_chord_repeat2,
    ACTIONS(142), 9,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
  [1601] = 9,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(21), 1,
      sym_tuplet_open,
    ACTIONS(210), 1,
      anon_sym_LBRACK,
    ACTIONS(237), 1,
      sym_step,
    ACTIONS(263), 1,
      anon_sym_RPAREN,
    ACTIONS(265), 1,
      sym_dynamic,
    STATE(35), 1,
      sym_pitch,
    ACTIONS(214), 2,
      anon_sym_R,
      anon_sym_r,
    STATE(39), 5,
      sym_tuplet,
      sym_chord,
      sym_note,
      sym_rest,
      aux_sym_slur_repeat1,
  [1634] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(92), 1,
      sym_step,
    ACTIONS(267), 1,
      sym_accidental,
    ACTIONS(269), 1,
      sym_octave,
    ACTIONS(90), 9,
      anon_sym_RPAREN,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1658] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(98), 12,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1676] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(120), 12,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1694] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(92), 1,
      sym_step,
    ACTIONS(271), 1,
      sym_accidental,
    ACTIONS(273), 1,
      sym_octave,
    ACTIONS(90), 9,
      anon_sym_LPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      anon_sym_LBRACK,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1718] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(275), 1,
      sym_octave,
    ACTIONS(102), 10,
      anon_sym_RPAREN,
      sym_dynamic,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1737] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(146), 11,
      anon_sym_LPAREN,
      anon_sym_RPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      sym_tuplet_open,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
      sym_tie,
      sym_articulation,
  [1754] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(277), 1,
      sym_octave,
    ACTIONS(102), 10,
      anon_sym_LPAREN,
      sym_dynamic,
      anon_sym_RBRACE,
      anon_sym_LBRACK,
      sym_step,
      anon_sym_R,
      anon_sym_r,
      sym_duration,
      sym_tie,
      sym_articulation,
  [1773] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(279), 1,
      anon_sym_RBRACK,
    ACTIONS(281), 1,
      sym_step,
    STATE(71), 1,
      sym_pitch,
    STATE(60), 2,
      sym_chord_note,
      aux_sym_chord_repeat1,
  [1790] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(284), 1,
      anon_sym_RBRACK,
    ACTIONS(286), 1,
      sym_step,
    STATE(71), 1,
      sym_pitch,
    STATE(60), 2,
      sym_chord_note,
      aux_sym_chord_repeat1,
  [1807] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(92), 1,
      sym_step,
    ACTIONS(288), 1,
      sym_accidental,
    ACTIONS(290), 1,
      sym_octave,
    ACTIONS(90), 2,
      anon_sym_RBRACK,
      sym_tie,
  [1824] = 5,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(286), 1,
      sym_step,
    ACTIONS(292), 1,
      anon_sym_RBRACK,
    STATE(71), 1,
      sym_pitch,
    STATE(60), 2,
      sym_chord_note,
      aux_sym_chord_repeat1,
  [1841] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(294), 4,
      anon_sym_tempo,
      anon_sym_time,
      anon_sym_key,
      anon_sym_clef,
  [1851] = 5,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(298), 1,
      aux_sym_header_token1,
    ACTIONS(300), 1,
      sym_staff_name,
    ACTIONS(302), 1,
      anon_sym_LPAREN,
    STATE(88), 1,
      sym_staff_attributes,
  [1867] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(286), 1,
      sym_step,
    STATE(71), 1,
      sym_pitch,
    STATE(61), 2,
      sym_chord_note,
      aux_sym_chord_repeat1,
  [1881] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(304), 1,
      sym_octave,
    ACTIONS(102), 3,
      anon_sym_RBRACK,
      sym_step,
      sym_tie,
  [1893] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(286), 1,
      sym_step,
    STATE(71), 1,
      sym_pitch,
    STATE(63), 2,
      sym_chord_note,
      aux_sym_chord_repeat1,
  [1907] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(306), 1,
      anon_sym_COMMA,
    ACTIONS(308), 1,
      anon_sym_RPAREN,
    STATE(72), 1,
      aux_sym_staff_attributes_repeat1,
  [1920] = 4,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(302), 1,
      anon_sym_LPAREN,
    ACTIONS(310), 1,
      aux_sym_header_token1,
    STATE(84), 1,
      sym_staff_attributes,
  [1933] = 3,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(314), 1,
      sym_tie,
    ACTIONS(312), 2,
      anon_sym_RBRACK,
      sym_step,
  [1944] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(306), 1,
      anon_sym_COMMA,
    ACTIONS(316), 1,
      anon_sym_RPAREN,
    STATE(73), 1,
      aux_sym_staff_attributes_repeat1,
  [1957] = 4,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(318), 1,
      anon_sym_COMMA,
    ACTIONS(321), 1,
      anon_sym_RPAREN,
    STATE(73), 1,
      aux_sym_staff_attributes_repeat1,
  [1970] = 3,
    ACTIONS(3), 1,
      sym_comment,
    STATE(78), 1,
      sym_staff_attribute,
    ACTIONS(323), 2,
      anon_sym_clef,
      anon_sym_instrument,
  [1981] = 3,
    ACTIONS(3), 1,
      sym_comment,
    STATE(69), 1,
      sym_staff_attribute,
    ACTIONS(323), 2,
      anon_sym_clef,
      anon_sym_instrument,
  [1992] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(325), 2,
      anon_sym_COMMA,
      anon_sym_RPAREN,
  [2000] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(327), 2,
      anon_sym_RBRACK,
      sym_step,
  [2008] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(321), 2,
      anon_sym_COMMA,
      anon_sym_RPAREN,
  [2016] = 3,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(329), 1,
      aux_sym_header_token1,
    ACTIONS(331), 1,
      sym_header_value,
  [2026] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(333), 1,
      sym_attribute_value,
  [2033] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(335), 1,
      aux_sym_header_token1,
  [2040] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(337), 1,
      anon_sym_COLON,
  [2047] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(339), 1,
      sym_directive_arg,
  [2054] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(341), 1,
      aux_sym_header_token1,
  [2061] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(343), 1,
      anon_sym_COLON,
  [2068] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(345), 1,
      anon_sym_COLON,
  [2075] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(347), 1,
      aux_sym_header_token1,
  [2082] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(349), 1,
      aux_sym_header_token1,
  [2089] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(351), 1,
      anon_sym_RPAREN,
  [2096] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(353), 1,
      ts_builtin_sym_end,
  [2103] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(355), 1,
      anon_sym_COLON,
  [2110] = 2,
    ACTIONS(296), 1,
      sym_comment,
    ACTIONS(357), 1,
      aux_sym_header_token1,
  [2117] = 2,
    ACTIONS(3), 1,
      sym_comment,
    ACTIONS(359), 1,
      anon_sym_LPAREN,
};

static const uint32_t ts_small_parse_table_map[] = {
  [SMALL_STATE(4)] = 0,
  [SMALL_STATE(5)] = 45,
  [SMALL_STATE(6)] = 90,
  [SMALL_STATE(7)] = 135,
  [SMALL_STATE(8)] = 176,
  [SMALL_STATE(9)] = 212,
  [SMALL_STATE(10)] = 250,
  [SMALL_STATE(11)] = 292,
  [SMALL_STATE(12)] = 334,
  [SMALL_STATE(13)] = 376,
  [SMALL_STATE(14)] = 418,
  [SMALL_STATE(15)] = 460,
  [SMALL_STATE(16)] = 496,
  [SMALL_STATE(17)] = 538,
  [SMALL_STATE(18)] = 580,
  [SMALL_STATE(19)] = 622,
  [SMALL_STATE(20)] = 664,
  [SMALL_STATE(21)] = 706,
  [SMALL_STATE(22)] = 740,
  [SMALL_STATE(23)] = 773,
  [SMALL_STATE(24)] = 806,
  [SMALL_STATE(25)] = 839,
  [SMALL_STATE(26)] = 872,
  [SMALL_STATE(27)] = 904,
  [SMALL_STATE(28)] = 936,
  [SMALL_STATE(29)] = 968,
  [SMALL_STATE(30)] = 1000,
  [SMALL_STATE(31)] = 1032,
  [SMALL_STATE(32)] = 1064,
  [SMALL_STATE(33)] = 1096,
  [SMALL_STATE(34)] = 1128,
  [SMALL_STATE(35)] = 1154,
  [SMALL_STATE(36)] = 1180,
  [SMALL_STATE(37)] = 1206,
  [SMALL_STATE(38)] = 1239,
  [SMALL_STATE(39)] = 1272,
  [SMALL_STATE(40)] = 1305,
  [SMALL_STATE(41)] = 1338,
  [SMALL_STATE(42)] = 1361,
  [SMALL_STATE(43)] = 1384,
  [SMALL_STATE(44)] = 1407,
  [SMALL_STATE(45)] = 1430,
  [SMALL_STATE(46)] = 1463,
  [SMALL_STATE(47)] = 1486,
  [SMALL_STATE(48)] = 1509,
  [SMALL_STATE(49)] = 1532,
  [SMALL_STATE(50)] = 1555,
  [SMALL_STATE(51)] = 1578,
  [SMALL_STATE(52)] = 1601,
  [SMALL_STATE(53)] = 1634,
  [SMALL_STATE(54)] = 1658,
  [SMALL_STATE(55)] = 1676,
  [SMALL_STATE(56)] = 1694,
  [SMALL_STATE(57)] = 1718,
  [SMALL_STATE(58)] = 1737,
  [SMALL_STATE(59)] = 1754,
  [SMALL_STATE(60)] = 1773,
  [SMALL_STATE(61)] = 1790,
  [SMALL_STATE(62)] = 1807,
  [SMALL_STATE(63)] = 1824,
  [SMALL_STATE(64)] = 1841,
  [SMALL_STATE(65)] = 1851,
  [SMALL_STATE(66)] = 1867,
  [SMALL_STATE(67)] = 1881,
  [SMALL_STATE(68)] = 1893,
  [SMALL_STATE(69)] = 1907,
  [SMALL_STATE(70)] = 1920,
  [SMALL_STATE(71)] = 1933,
  [SMALL_STATE(72)] = 1944,
  [SMALL_STATE(73)] = 1957,
  [SMALL_STATE(74)] = 1970,
  [SMALL_STATE(75)] = 1981,
  [SMALL_STATE(76)] = 1992,
  [SMALL_STATE(77)] = 2000,
  [SMALL_STATE(78)] = 2008,
  [SMALL_STATE(79)] = 2016,
  [SMALL_STATE(80)] = 2026,
  [SMALL_STATE(81)] = 2033,
  [SMALL_STATE(82)] = 2040,
  [SMALL_STATE(83)] = 2047,
  [SMALL_STATE(84)] = 2054,
  [SMALL_STATE(85)] = 2061,
  [SMALL_STATE(86)] = 2068,
  [SMALL_STATE(87)] = 2075,
  [SMALL_STATE(88)] = 2082,
  [SMALL_STATE(89)] = 2089,
  [SMALL_STATE(90)] = 2096,
  [SMALL_STATE(91)] = 2103,
  [SMALL_STATE(92)] = 2110,
  [SMALL_STATE(93)] = 2117,
};

static const TSParseActionEntry ts_parse_actions[] = {
  [0] = {.entry = {.count = 0, .reusable = false}},
  [1] = {.entry = {.count = 1, .reusable = false}}, RECOVER(),
  [3] = {.entry = {.count = 1, .reusable = true}}, SHIFT_EXTRA(),
  [5] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_source_file, 0, 0, 0),
  [7] = {.entry = {.count = 1, .reusable = true}}, SHIFT(86),
  [9] = {.entry = {.count = 1, .reusable = true}}, SHIFT(85),
  [11] = {.entry = {.count = 1, .reusable = true}}, SHIFT(52),
  [13] = {.entry = {.count = 1, .reusable = true}}, SHIFT(31),
  [15] = {.entry = {.count = 1, .reusable = false}}, SHIFT(31),
  [17] = {.entry = {.count = 1, .reusable = true}}, SHIFT(64),
  [19] = {.entry = {.count = 1, .reusable = true}}, SHIFT(3),
  [21] = {.entry = {.count = 1, .reusable = true}}, SHIFT(37),
  [23] = {.entry = {.count = 1, .reusable = true}}, SHIFT(66),
  [25] = {.entry = {.count = 1, .reusable = false}}, SHIFT(7),
  [27] = {.entry = {.count = 1, .reusable = true}}, SHIFT(5),
  [29] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0),
  [31] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(86),
  [34] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(85),
  [37] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(52),
  [40] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(31),
  [43] = {.entry = {.count = 2, .reusable = false}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(31),
  [46] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(64),
  [49] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(2),
  [52] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(37),
  [55] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(66),
  [58] = {.entry = {.count = 2, .reusable = false}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(7),
  [61] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_source_file_repeat1, 2, 0, 0), SHIFT_REPEAT(5),
  [64] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_source_file, 1, 0, 0),
  [66] = {.entry = {.count = 1, .reusable = true}}, SHIFT(2),
  [68] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_note, 1, 0, 0),
  [70] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_note, 1, 0, 0),
  [72] = {.entry = {.count = 1, .reusable = true}}, SHIFT(12),
  [74] = {.entry = {.count = 1, .reusable = true}}, SHIFT(21),
  [76] = {.entry = {.count = 1, .reusable = false}}, SHIFT(21),
  [78] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_rest, 1, 0, 2),
  [80] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_rest, 1, 0, 2),
  [82] = {.entry = {.count = 1, .reusable = true}}, SHIFT(10),
  [84] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_chord, 3, 0, 0),
  [86] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_chord, 3, 0, 0),
  [88] = {.entry = {.count = 1, .reusable = true}}, SHIFT(18),
  [90] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_pitch, 1, 0, 1),
  [92] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_pitch, 1, 0, 1),
  [94] = {.entry = {.count = 1, .reusable = true}}, SHIFT(9),
  [96] = {.entry = {.count = 1, .reusable = false}}, SHIFT(8),
  [98] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_pitch, 2, 0, 5),
  [100] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_pitch, 2, 0, 5),
  [102] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_pitch, 2, 0, 4),
  [104] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_pitch, 2, 0, 4),
  [106] = {.entry = {.count = 1, .reusable = false}}, SHIFT(15),
  [108] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_rest, 2, 0, 2),
  [110] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_rest, 2, 0, 2),
  [112] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_note, 2, 0, 0),
  [114] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_note, 2, 0, 0),
  [116] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_note, 3, 0, 0),
  [118] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_note, 3, 0, 0),
  [120] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_pitch, 3, 0, 7),
  [122] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_pitch, 3, 0, 7),
  [124] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_rest, 3, 0, 2),
  [126] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_rest, 3, 0, 2),
  [128] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_chord_repeat2, 2, 0, 0),
  [130] = {.entry = {.count = 1, .reusable = false}}, REDUCE(aux_sym_chord_repeat2, 2, 0, 0),
  [132] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_chord_repeat2, 2, 0, 0), SHIFT_REPEAT(21),
  [135] = {.entry = {.count = 2, .reusable = false}}, REDUCE(aux_sym_chord_repeat2, 2, 0, 0), SHIFT_REPEAT(21),
  [138] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_chord, 4, 0, 0),
  [140] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_chord, 4, 0, 0),
  [142] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_chord, 5, 0, 0),
  [144] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_chord, 5, 0, 0),
  [146] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_suffix, 1, 0, 0),
  [148] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_suffix, 1, 0, 0),
  [150] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_slur, 2, 0, 0),
  [152] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_slur, 2, 0, 0),
  [154] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_tuplet, 2, 0, 3),
  [156] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_tuplet, 2, 0, 3),
  [158] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_slur, 3, 0, 0),
  [160] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_slur, 3, 0, 0),
  [162] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_tuplet, 3, 0, 3),
  [164] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_tuplet, 3, 0, 3),
  [166] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_declaration, 5, 0, 9),
  [168] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_staff_declaration, 5, 0, 9),
  [170] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_declaration, 4, 0, 6),
  [172] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_staff_declaration, 4, 0, 6),
  [174] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_header, 3, 0, 8),
  [176] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_header, 3, 0, 8),
  [178] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_declaration, 3, 0, 6),
  [180] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_staff_declaration, 3, 0, 6),
  [182] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_header, 4, 0, 10),
  [184] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_header, 4, 0, 10),
  [186] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_barline, 1, 0, 0),
  [188] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_barline, 1, 0, 0),
  [190] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_directive, 5, 0, 11),
  [192] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_directive, 5, 0, 11),
  [194] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_declaration, 4, 0, 9),
  [196] = {.entry = {.count = 1, .reusable = false}}, REDUCE(sym_staff_declaration, 4, 0, 9),
  [198] = {.entry = {.count = 1, .reusable = true}}, SHIFT(41),
  [200] = {.entry = {.count = 1, .reusable = true}}, SHIFT(58),
  [202] = {.entry = {.count = 1, .reusable = true}}, SHIFT(43),
  [204] = {.entry = {.count = 1, .reusable = true}}, SHIFT(49),
  [206] = {.entry = {.count = 1, .reusable = true}}, SHIFT(40),
  [208] = {.entry = {.count = 1, .reusable = true}}, SHIFT(23),
  [210] = {.entry = {.count = 1, .reusable = true}}, SHIFT(68),
  [212] = {.entry = {.count = 1, .reusable = true}}, SHIFT(56),
  [214] = {.entry = {.count = 1, .reusable = true}}, SHIFT(34),
  [216] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0), SHIFT_REPEAT(52),
  [219] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0), SHIFT_REPEAT(38),
  [222] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0),
  [224] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0), SHIFT_REPEAT(68),
  [227] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0), SHIFT_REPEAT(56),
  [230] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_tuplet_repeat1, 2, 0, 0), SHIFT_REPEAT(34),
  [233] = {.entry = {.count = 1, .reusable = true}}, SHIFT(24),
  [235] = {.entry = {.count = 1, .reusable = true}}, SHIFT(45),
  [237] = {.entry = {.count = 1, .reusable = true}}, SHIFT(53),
  [239] = {.entry = {.count = 1, .reusable = true}}, SHIFT(38),
  [241] = {.entry = {.count = 1, .reusable = true}}, SHIFT(25),
  [243] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0),
  [245] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0), SHIFT_REPEAT(45),
  [248] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0), SHIFT_REPEAT(37),
  [251] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0), SHIFT_REPEAT(68),
  [254] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0), SHIFT_REPEAT(53),
  [257] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_slur_repeat1, 2, 0, 0), SHIFT_REPEAT(34),
  [260] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_chord_repeat2, 2, 0, 0), SHIFT_REPEAT(58),
  [263] = {.entry = {.count = 1, .reusable = true}}, SHIFT(22),
  [265] = {.entry = {.count = 1, .reusable = true}}, SHIFT(39),
  [267] = {.entry = {.count = 1, .reusable = true}}, SHIFT(57),
  [269] = {.entry = {.count = 1, .reusable = false}}, SHIFT(54),
  [271] = {.entry = {.count = 1, .reusable = true}}, SHIFT(59),
  [273] = {.entry = {.count = 1, .reusable = true}}, SHIFT(54),
  [275] = {.entry = {.count = 1, .reusable = false}}, SHIFT(55),
  [277] = {.entry = {.count = 1, .reusable = true}}, SHIFT(55),
  [279] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_chord_repeat1, 2, 0, 0),
  [281] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_chord_repeat1, 2, 0, 0), SHIFT_REPEAT(62),
  [284] = {.entry = {.count = 1, .reusable = true}}, SHIFT(6),
  [286] = {.entry = {.count = 1, .reusable = true}}, SHIFT(62),
  [288] = {.entry = {.count = 1, .reusable = true}}, SHIFT(67),
  [290] = {.entry = {.count = 1, .reusable = true}}, SHIFT(8),
  [292] = {.entry = {.count = 1, .reusable = true}}, SHIFT(36),
  [294] = {.entry = {.count = 1, .reusable = true}}, SHIFT(93),
  [296] = {.entry = {.count = 1, .reusable = false}}, SHIFT_EXTRA(),
  [298] = {.entry = {.count = 1, .reusable = false}}, SHIFT(29),
  [300] = {.entry = {.count = 1, .reusable = false}}, SHIFT(70),
  [302] = {.entry = {.count = 1, .reusable = false}}, SHIFT(75),
  [304] = {.entry = {.count = 1, .reusable = true}}, SHIFT(15),
  [306] = {.entry = {.count = 1, .reusable = true}}, SHIFT(74),
  [308] = {.entry = {.count = 1, .reusable = true}}, SHIFT(81),
  [310] = {.entry = {.count = 1, .reusable = true}}, SHIFT(33),
  [312] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_chord_note, 1, 0, 0),
  [314] = {.entry = {.count = 1, .reusable = true}}, SHIFT(77),
  [316] = {.entry = {.count = 1, .reusable = true}}, SHIFT(87),
  [318] = {.entry = {.count = 2, .reusable = true}}, REDUCE(aux_sym_staff_attributes_repeat1, 2, 0, 0), SHIFT_REPEAT(74),
  [321] = {.entry = {.count = 1, .reusable = true}}, REDUCE(aux_sym_staff_attributes_repeat1, 2, 0, 0),
  [323] = {.entry = {.count = 1, .reusable = true}}, SHIFT(82),
  [325] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_attribute, 3, 0, 12),
  [327] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_chord_note, 2, 0, 0),
  [329] = {.entry = {.count = 1, .reusable = false}}, SHIFT(28),
  [331] = {.entry = {.count = 1, .reusable = false}}, SHIFT(92),
  [333] = {.entry = {.count = 1, .reusable = true}}, SHIFT(76),
  [335] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_attributes, 3, 0, 0),
  [337] = {.entry = {.count = 1, .reusable = true}}, SHIFT(80),
  [339] = {.entry = {.count = 1, .reusable = false}}, SHIFT(89),
  [341] = {.entry = {.count = 1, .reusable = true}}, SHIFT(26),
  [343] = {.entry = {.count = 1, .reusable = true}}, SHIFT(65),
  [345] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_header_key, 1, 0, 0),
  [347] = {.entry = {.count = 1, .reusable = true}}, REDUCE(sym_staff_attributes, 4, 0, 0),
  [349] = {.entry = {.count = 1, .reusable = true}}, SHIFT(27),
  [351] = {.entry = {.count = 1, .reusable = true}}, SHIFT(32),
  [353] = {.entry = {.count = 1, .reusable = true}},  ACCEPT_INPUT(),
  [355] = {.entry = {.count = 1, .reusable = true}}, SHIFT(79),
  [357] = {.entry = {.count = 1, .reusable = true}}, SHIFT(30),
  [359] = {.entry = {.count = 1, .reusable = true}}, SHIFT(83),
};

#ifdef __cplusplus
extern "C" {
#endif
#ifdef TREE_SITTER_HIDE_SYMBOLS
#define TS_PUBLIC
#elif defined(_WIN32)
#define TS_PUBLIC __declspec(dllexport)
#else
#define TS_PUBLIC __attribute__((visibility("default")))
#endif

TS_PUBLIC const TSLanguage *tree_sitter_takt(void) {
  static const TSLanguage language = {
    .version = LANGUAGE_VERSION,
    .symbol_count = SYMBOL_COUNT,
    .alias_count = ALIAS_COUNT,
    .token_count = TOKEN_COUNT,
    .external_token_count = EXTERNAL_TOKEN_COUNT,
    .state_count = STATE_COUNT,
    .large_state_count = LARGE_STATE_COUNT,
    .production_id_count = PRODUCTION_ID_COUNT,
    .field_count = FIELD_COUNT,
    .max_alias_sequence_length = MAX_ALIAS_SEQUENCE_LENGTH,
    .parse_table = &ts_parse_table[0][0],
    .small_parse_table = ts_small_parse_table,
    .small_parse_table_map = ts_small_parse_table_map,
    .parse_actions = ts_parse_actions,
    .symbol_names = ts_symbol_names,
    .field_names = ts_field_names,
    .field_map_slices = ts_field_map_slices,
    .field_map_entries = ts_field_map_entries,
    .symbol_metadata = ts_symbol_metadata,
    .public_symbol_map = ts_symbol_map,
    .alias_map = ts_non_terminal_alias_map,
    .alias_sequences = &ts_alias_sequences[0][0],
    .lex_modes = ts_lex_modes,
    .lex_fn = ts_lex,
    .primary_state_ids = ts_primary_state_ids,
  };
  return &language;
}
#ifdef __cplusplus
}
#endif
