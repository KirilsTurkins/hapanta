# Syntactic grammar

This chapter specifies how to recover a statement tree and an expression tree from the tokens of a file. It separates the shape of the tree from restrictions such as whether an axis exists, a name is in scope or a verb accepts the supplied form. All three restrictions can make a syntactically complete expression invalid.

## Grammar notation

Productions use `=` for definition, juxtaposition for sequence, `|` for alternatives, square brackets for zero or one occurrence and braces for zero or more. Parentheses group grammar terms. Quoted punctuation is a source token. For example, `"[" [ expression ] "]"` describes a pair of source brackets containing at most one expression. The metasyntactic brackets themselves consume no token.

`name`, `dataName`, `verbName`, `number`, `text`, `bytes` and `character` are lexical classes. `end` is the logical statement boundary. `indent` and `dedent` stand for changes of level under the [layout rules](02-lexical-structure.md#layout-of-bodies). No source glyph represents them. Each production applies at its own nesting level. A comma in an inner record cannot split an outer selector.

## Files and declarations

```ebnf
file        = { statement }
statement   = definition | equation | law | test
            | guard | continuation | result
definition  = ( name arrow | "_" "←" ) expression end
equation    = [ "⎕" | "▦" ] [ pattern ] verbName pattern arrow body
arrow       = "←" | "⇐"
body        = expression end | end indent statement
              { statement } dedent
law         = [ "⎕" ] call "⊨" expression end
test        = text "⊨" body
guard       = expression ":" expression end
continuation = tagPattern "↞" expression end
result      = expression end
```

Scan for the first ungrouped `←`, `⇐`, `⊨`, `↞` or `:`. Its position determines the head and the rest of the line supplies the right side. An empty head is invalid. With no separator the statement is an expression. A colon in a record, a dimension or an axis selector is grouped. Consequently `n > 0 : ⟨ok: n⟩` has one guard and one record field.

A single name before a binding arrow is a definition, including a verb alias. A single `_` before `←` [discards the value](05-evaluation-order.md#completion-of-an-equation). For an equation, the first ungrouped verb name after the optional request or [GPU placement](18-functions.md#gpu-placement) marker is the declared verb. The pattern that follows is required. In a test, exactly one text literal precedes `⊨`. Any other such head is a law and must designate a valid call on forms.

These productions are subject to context. Sharing with `⇐` and tests are confined to module level. A guard belongs inside a body. Imported modules cannot execute a script on import. An equation body must supply an answer on every normal path. A test block consists of setup and checks under the [test rules](26-error-handling.md).

## Patterns

```ebnf
pattern      = simplePattern | "∷" dataName | "…" binder
simplePattern = binder | scalarLiteral | recordPattern | cellPattern
binder       = name | "_"
literal      = scalarLiteral | bytes
scalarLiteral = number | text | character | "true" | "false"
recordPattern = "⟨" [ fieldPattern { "," fieldPattern } ] "⟩"
fieldPattern = dataName ":" simplePattern
cellPattern  = binder "∷" expression
tagPattern   = "⟨" dataName ":" unpack "⟩"
unpack       = binder | "⟨" [ item { "," item } ] "⟩"
item         = dataName ":" unpack
```

The pattern grammar gives the available shapes. Placement constraints come from [equation selection](18-functions.md) and [tag propagation](26-error-handling.md). A form parameter and a residual pattern occupy an argument position. A cell annotation describes the amount of an argument consumed. A record pattern destructures one record. A computed field name cannot declare a binder. A leading `∷` in a heading consumes exactly one data name as a form parameter. In an expression the same glyph can be a monad or a dyad. Only the complete argument pattern admits the form-parameter and residual prefixes. A pattern nested inside a record uses `simplePattern`.

## Expressions and calls

```ebnf
expression = data | verb | call
call       = verb expression | data verb expression
           | focus "⍙" expression
data       = dataAtom { "‿" dataAtom }
dataAtom   = selectable | constructor { labels }
selectable = base { suffix }
base       = dataName | "⍺" | "⍵" | "·" | "(" expression ")" | region
region     = "▦" "(" expression ")"
constructor = literal | record | stack
stack      = "[" [ expression { "⋄" expression } ] "]"
record     = "⟨" [ field { "," field } ] "⟩"
field      = ( dataName | "(" expression ")" ) ":" expression
```

An ungrouped comma in a record separates fields. To join two strings in a field, group the expression as in `⟨name: (first , last), active: true⟩`. The first comma joins `first` and `last`. The second starts the `active` field.

A grouped expression is a `base` only if its contents have data role. A grouped verb is a verb atom. A completed call is grammatically data even if its value can later be given a verb name. Build a strand before applying a verb. Read the remaining right side as a complete expression. For example `a F b G c` is a dyad with left child `a` and right child `b G c`. There is no separate precedence level for multiplication.

A bare verb can stand as a definition's right side or a record field. A trailing bare named verb in `F G` leaves a call incomplete. A brace or direct view may serve as a verb-valued argument. The state-forming dyad `⍠` can take its step verb directly. A direct view immediately before `⍙` denotes the path argument. Otherwise a leading view with an argument is a call.

## Paths, labels and brackets

```ebnf
suffix     = "." dataName | "." "(" expression ")"
           | bracket | labels
labels     = "@" "[" [ dataName { "," dataName } ] "]"
bracket    = "[" subscript { "," subscript } "]"
subscript  = [ dataName ":" ] expression [ "…" expression ]
focus      = "_" suffix { suffix }
verbPath   = selectable "." verbName
```

Direct field or bracket selection starts from a name, an argument reference, a focus root or a grouped expression. A path can continue through multiple fields and selections. Group a literal constructor to select from it, as in `([2 ⋄ 5])[1]`. Literal axis labels can attach directly to a stack. A verb component ends a data path and changes its role. A path of the form `package.module.name` is resolved under [module rules](06-modules.md).

An empty leading pair `[]` is a stack. An empty postfix pair `xs[]` is invalid. After data the bracket contents identify dimensions if the base denotes a form, or selectors if it denotes a value. In a selector both endpoints of a slice are required. An initial comma can be the ravel verb of one subscript. Parenthesize comma expressions where a comma would otherwise separate items.

## Verb construction

```ebnf
verb       = modified [ joiner modified | "⟜" data ]
           | data "⊸" modified
modified   = verbAtom { postfix }
verbAtom   = verbName | verbPath | primitive | focus
           | "(" verb ")" | brace | fork
brace      = "{" expression "}"
fork       = "⟦" verb "⋄" verb "⋄" verb "⟧"
joiner     = "∘" | "⍥" | "⌾" | "."
postfix    = ( "/" [ "₂" ] | "\" ) [ axis ]
           | "¨" | "⌸" | "⍨" | "∵" | "⌜"
           | "⍤" rank | ( "⍣" | "⌺" ) count
axis       = "@" ( name | number )
rank       = number | "(" expression [ "," expression ] ")"
count      = number | "(" expression ")"
```

A primitive is one of the following single verb tokens. This list describes syntactic admissibility. For example, `√` has only a monadic arithmetic meaning, while `=` requires two arguments.

```text
+ - × ÷ ∣ ⌊ ⌈ ⋆ √ ⍟ ! ⊤ ⊥ ⍕
= ≠ < ≤ > ≥ ≡ ≢ ∧ ∨ ⊻ ¬ ⊣ ⊢
, ⍪ ⍴ ⍳ ⍸ ⊂ ⊃ ↑ ↓ ⌽ ⍉ ▽ @
⍋ ⍒ ∊ ∪ ∩ ∖ ⍷ ⊆ ⊐ ⊒ ⊔ ⍙
∷ ⍰ → ⇝ ⎕ ⍞ ⍠ ↯
```

Postfixes accumulate from left to right before a binary modifier joins operands. Group a binary-derived verb to use it as an operand of another binary modifier. In `(+/)⌺3` the window operand is the addition fold. In `(F∘G)⍤1` the rank applies to the whole composition. The three branches of a fork must each be verbs.

## Token boundaries that affect the tree

Three scans have different jobs. The statement scan skips all balanced groups. A list scan splits only at a separator of the current level. The expression scan consumes a word, which can include postfixes and binding, before recursing on the remaining argument. An empty stack and an empty record are legal. A separator with no item on either side is a syntax error.

| Source | First distinction made by the parser |
| --- | --- |
| `[x ⋄ y]` | A stack with two items |
| `a[x,y]` | Two subscripts of `a` |
| `a[, x]` | One subscript with a monadic ravel |
| `a[(x , y)]` | One subscript with a dyadic join |
| `⟨a: (x , y), b: z⟩` | Two fields, with a join in the first value |
| `(x F y) G z` | The first operand of `G` is a completed call |
| `F∘G¨ z` | The right operand of composition is `G¨` |
| `(F∘G)¨ z` | Each applies the entire composition |
| `data@[row]` | Axis labeling, with no space between `@` and `[` |
| `names @ [row]` | An axis verb with a stack as right argument |

```hapanta
"List separators respect grouping" ⊨
    v ← 8‿9‿10
    i ← 2‿0
    j ← 1‿1
    v[(i , j)] ≡ 10‿8‿9‿9
    v[, [i ⋄ j]] ≡ 10‿8‿9‿9
    r ← ⟨positions: (i , j), values: v⟩
    r.values[r.positions] ≡ 10‿8‿9‿9
```

```hapanta reject
⍝ missing item after
days ← [1 ⋄ 2 ⋄]
```

## Worked parse

```hapanta
Double x ← x × 2

"Group a call to finish it early" ⊨
    (Double (3) + 1) ≡ 8
    ((Double 3) + 1) ≡ 7
    (+/ 2‿3 × 4‿5) ≡ 23
    (([2 ⋄ 5])[1]) ≡ 5
```

The last expression on the left of the third comparison has one fold node, with operand `+`. Its argument is a multiplication node. The two children of that node are strands, each of length two. The products 8 and 15 become the two inputs to the fold.

The following token sequence lacks an operation between two complete data expressions. Spaces have no concatenation meaning.

```hapanta reject
⍝ adjacent data require a verb
bad ← 2 3
```
