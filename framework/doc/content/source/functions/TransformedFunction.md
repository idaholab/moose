# TransformedFunction

!syntax description /Functions/TransformedFunction

## Description

`TransformedFunction` evaluates another function $f$, given by [!param](/Functions/TransformedFunction/function),
at transformed coordinates and time, and applies an outer expression $G$ to the result:

!equation
g(x, y, z, t) = G\left(x, y, z, t, f(X, Y, Z, T)\right)

Each transformed argument is a parsed expression in $x$, $y$, $z$, and $t$, given by
[!param](/Functions/TransformedFunction/x_transform), [!param](/Functions/TransformedFunction/y_transform),
[!param](/Functions/TransformedFunction/z_transform), and [!param](/Functions/TransformedFunction/t_transform).
Each defaults to the identity. The outer expression [!param](/Functions/TransformedFunction/expression) is
a parsed expression in $x$, $y$, $z$, $t$, and $f$, and defaults to $f$. Named constants for both kinds of
expressions are given with [!param](/Functions/TransformedFunction/constant_names) and
[!param](/Functions/TransformedFunction/constant_expressions).

Gradients, time derivatives, and automatic differentiation (AD) derivatives are propagated through the
transforms, $f$, and $G$ by the chain rule. The derivatives of the parsed expressions are computed
symbolically, so AD evaluation does not require just-in-time compilation. $f$ must support AD
evaluation, either directly or through its `gradient` and `timeDerivative` methods.

A common use is interpolating tabulated data in transformed variables. For an Arrhenius-type
diffusivity, $\ln D$ is linear in $1/T$, so the data are tabulated as $\ln D$ on a grid of
$10^4/T$ and a second, environmental condition, and interpolated with [PiecewiseBilinear.md]. The
`TransformedFunction` then maps the temperature to $10^4/T$ before the interpolation, and exponentiates
and adds a term linear in the environmental condition afterward.

## Example Input Syntax

!listing test/tests/functions/transformed_function/transformed_function.i block=Functions

!syntax parameters /Functions/TransformedFunction

!syntax inputs /Functions/TransformedFunction

!syntax children /Functions/TransformedFunction
