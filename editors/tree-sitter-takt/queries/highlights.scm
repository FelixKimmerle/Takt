; Takt (.takt) syntax highlighting queries for Helix / Tree-sitter

(comment) @comment

(header_key) @keyword
(header_value) @string

(staff_name) @namespace
(attribute_key) @variable.other.member
(attribute_value) @constant

(step) @variable
(octave) @constant.numeric.integer
(accidental) @operator
(duration) @constant.numeric
(rest_symbol) @type.builtin

(barline) @punctuation.delimiter
(directive_name) @function.macro
(directive_arg) @string.special
"@" @function.macro

(dynamic) @attribute
(tuplet_open) @keyword.operator
(tie) @operator
(articulation) @attribute
(lyric) @string

["[" "]" "}" "(" ")"] @punctuation.bracket
[":" ","] @punctuation.delimiter
