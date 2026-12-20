/// <reference types="tree-sitter-cli/dsl" />
// Tree-sitter grammar for Takt (.takt) sheet music notation

module.exports = grammar({
  name: "takt",

  extras: ($) => [/[ \t\r\n]+/, $.comment],

  rules: {
    source_file: ($) =>
      repeat(
        choice(
          $.staff_declaration,
          $.header,
          $.barline,
          $.directive,
          $.dynamic,
          $.tuplet,
          $.slur,
          $.chord,
          $.rest,
          $.note,
          $.lyric
        )
      ),

    comment: (_) => token(seq("//", /[^\n]*/)),

    header: ($) =>
      seq(
        field("key", $.header_key),
        ":",
        optional(field("value", $.header_value)),
        /\r?\n/
      ),

    header_key: (_) =>
      choice(
        "title",
        "subtitle",
        "composer",
        "tempo",
        "time",
        "key",
        "clef",
        "instrument"
      ),

    // Matches everything until newline or '//' comment (allows '/' in time signatures like 3/4)
    header_value: (_) => token(prec(-1, /([^/\n]|\/[^/\n])+/)),

    staff_declaration: ($) =>
      seq(
        field("keyword", alias("staff", $.header_key)),
        ":",
        optional(field("name", $.staff_name)),
        optional($.staff_attributes),
        /\r?\n/
      ),

    staff_name: (_) => token(prec(-1, /[^(\n/]+/)),

    staff_attributes: ($) =>
      seq("(", $.staff_attribute, repeat(seq(",", $.staff_attribute)), ")"),

    staff_attribute: ($) =>
      seq(
        field("key", alias(choice("clef", "instrument"), $.attribute_key)),
        ":",
        field("value", $.attribute_value)
      ),

    attribute_value: (_) => /[A-Za-z0-9_#+-]+/,

    barline: (_) => choice(":|:", ":|", "|:", "|]", "||", "|"),

    directive: ($) =>
      seq(
        "@",
        field("name", alias(choice("time", "key", "clef", "tempo"), $.directive_name)),
        "(",
        field("argument", $.directive_arg),
        ")"
      ),

    directive_arg: (_) => /[^)\n]+/,

    dynamic: (_) =>
      token(seq("\\", choice("pp", "mp", "mf", "ff", "p", "f"))),

    tuplet: ($) =>
      seq(
        field("open", $.tuplet_open),
        repeat(choice($.dynamic, $.slur, $.chord, $.rest, $.note, $.lyric)),
        "}"
      ),

    tuplet_open: (_) =>
      token(seq(/[0-9]+/, optional(seq(":", /[0-9]+/)), "{")),

    slur: ($) =>
      seq(
        "(",
        repeat(choice($.dynamic, $.tuplet, $.chord, $.rest, $.note, $.lyric)),
        ")"
      ),

    chord: ($) =>
      seq(
        "[",
        repeat1($.chord_note),
        "]",
        optional($.duration),
        repeat($.suffix)
      ),

    chord_note: ($) => seq($.pitch, optional($.tie)),

    note: ($) => seq($.pitch, optional($.duration), repeat($.suffix)),

    pitch: ($) =>
      seq(
        field("step", $.step),
        optional(field("accidental", $.accidental)),
        optional(field("octave", $.octave))
      ),

    step: (_) => /[A-Ga-g]/,

    accidental: (_) => token.immediate(choice("##", "bb", "#", "b", "=")),

    octave: (_) => token.immediate(/[0-8]/),

    rest: ($) =>
      seq(
        field("symbol", alias(choice("R", "r"), $.rest_symbol)),
        optional($.duration),
        repeat($.suffix)
      ),

    duration: (_) =>
      token.immediate(
        choice(
          seq("/", choice("32", "16", "1", "2", "4", "8"), optional(choice("..", "."))),
          choice("..", ".")
        )
      ),

    suffix: ($) => choice($.tie, $.articulation),

    tie: (_) => token.immediate("~"),

    articulation: (_) => token.immediate(choice("!", "^", "_", "@")),

    lyric: (_) => /"([^"\\\n]|\\.)*"/,
  },
});
