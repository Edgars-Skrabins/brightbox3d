# Spec 0038: Selectors are read as written

Status: **done** (requested 2026-12-29, implemented 2026-12-29)
Written: 2026-12-29
Last updated: 2026-12-29

## 1. Goal

Style sheets support the child combinator, accept any white space, and report selectors that are not supported.

## 2. Current state

- `StyleSheet::Parse` splits a selector only at spaces. In `Panel > Button` the `>` becomes a part that matches any element, so a direct child never matches.
- A line break or tab between two parts joins them into one.
- `A + B`, `A ~ B` and `A[name]` are read as something else without a warning.

## 3. Design

- Every kind of white space separates parts. `>` also works without white space around it.
- `SimpleSelector` has a `Combinator`, `Descendant` or `Child`, that says how it relates to the part before it.
- `Matches` tries every ancestor for a descendant part, so `A > B C` finds the right `B` when several are nested.
- A selector with an unsupported character, or with a `>` at its start, end or beside another `>`, is dropped with the warning `CssUnsupportedSelector`. The other selectors of the rule stay.
- A selector with an unknown pseudo-class is dropped too. Before, `Button:wobble` warned but styled every button.

## 4. Tests

`CssTests`: direct and nested children, no spaces around `>`, line breaks and tabs, backtracking, and a warning for every unsupported form.
