# Names, bindings and scope

Every use of a name has a grammatical role and a binding. Spelling fixes the role before lookup. Lookup identifies the declaration, parameter, captured value, extent or built-in denoted by that occurrence. Two uses can have the same spelling and different bindings in nested scopes.

## Kinds of binding

| Occurrence | Binding introduced |
| --- | --- |
| `items ← expression` | The resulting value in the current scope |
| `Add ← +` | A verb value which can appear in verb position |
| `Scale x ← …` | One monadic equation and its parameter |
| `a Scale b ← …` | One dyadic equation and two parameters |
| `w∷ℤ[day:n]` | A cell parameter and a length variable within the equation |
| `∷target` in a heading | A form supplied as a whole argument |
| `⟨found: row⟩ ↞ result` | A payload in the continuation after a successful match |
| `⟨key: Key⟩` in a pattern | A verb binding for the value in the field called `key` |

The discard `_ ← expression` introduces no name. It may appear several times in one scope. Writing `_ ⇐ expression` is an error because there is no name to share.

A binding is immutable. Evaluating a right side and binding its result happens once for that occurrence in that activation. Later uses of a bound value do not repeat its construction. This matters when the value contains a [handle](24-memory-model.md) or a [request](23-requests.md).

`←` makes a declaration local to its scope. At module level `⇐` additionally shares the name with clients that can reach the module. An equation does not automatically share the names it calls. A library may keep a representation key, a parser and several helper verbs local while sharing one public operation.

## Visibility in a block

Read declarations in statement order. An ordinary initializer uses the bindings already visible at that point. The new name is available following the declaration. An inner scope first searches its own bindings, then its lexical parent, continuing to the module. A parameter or a new local can hide an outer binding. The use of a name at a call site cannot change the lexical environment of a previously constructed verb.

```hapanta
rate ← 3

Invoice rate ←
    Apply amount ← amount × rate
    Apply 5

"An argument has its own scope" ⊨
    (Invoice 4) ≡ 20
    rate ≡ 3
```

An equation has access to itself for recursion. A result law can appear before its associated equation. It contributes a contract, without supplying a callable implementation at that position. Ordinary references to later value bindings are invalid.

```hapanta reject
⍝ unbound name later
first ← later + 1
later ← 9
```

A test body creates a scope. Setup bindings in one test are unavailable to a second test. Tests may use preceding module declarations. A guard ends the current activation on success and provides no additional scope to subsequent statements.

## Repeated names

Declaring a second ordinary binding of the same name in one scope is an error. This rule includes argument binders, locals and names introduced by a successful tag pattern. The ignore pattern `_` introduces no binding. Repetition of an extent variable in one contract imposes an equality constraint. It does not declare multiple local variables.

```hapanta reject
⍝ duplicate binding count
count ← 2
count ← count + 1
```

Several equation headings of the same name can contribute [distinct cases](18-functions.md) at a given valence. A single verb can have both valences. An alias binding and an equation of the same name in the same scope conflict. All cases share the visibility of the verb. A client cannot add a case to an imported definition.

Built-in scalar form names and the two flag literals cannot be rebound. Field labels belong to the record and axis labels belong to the shape. A field named `text` does not rebind the built-in form `text`. A value named `day` does not supply the extent in `ℤ[day]`. The latter declares an axis label.

## Captures and verb values

An equation created inside another equation can retain values from the enclosing activation. Each construction fixes its own environment, including values reached only on some branches. The environment is retained as long as needed by the verb. Capturing a resource handle preserves the restrictions of the original grant and lifetime.

```hapanta
Shift by ←
    Move x ← x + by
    Move

"Two closures have different environments" ⊨
    Up ← Shift 4
    Down ← Shift ¯2
    (Up 10) ≡ 14
    (Down 10) ≡ 8
    (Up Down 10) ≡ 12
```

A name with verb spelling used as a definition requires a verb value. A field can hold such a value under a data label. In `Read ← store.read`, `store.read` fetches the field once. `Read key` applies that verb. No implicit receiver is inserted. A record passed to a higher-order equation can provide the operation as an explicit argument.

## Qualified and computed names

A statically spelled three-component path rooted in `here`, `std` or a declared dependency alias can select a shared module member. The [package resolver](06-modules.md) establishes its identity before execution. An ordinary record path is evaluated through field selection. A parenthesized component in `record.(name)` supplies a runtime field name. It cannot introduce a new module dependency, execute source or grant access to a private declaration.

For example `std.array.At` identifies one library verb. `data.array.count` may select successive fields of a record. `data.("array").count` makes the first field lookup explicit. Choosing a dependency alias that is also a common record root makes static paths harder to read. A project can avoid that ambiguity at its package boundary.
