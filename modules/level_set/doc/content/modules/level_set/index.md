# Level Set Module

The level set module solves the level set equation for a front carried by a known velocity. The
[Theory Manual](level_set/theory.md) describes the three methods it provides: the level set equation
alone, the conservative level set method with re-initialization, and the monolithic conservative
level set method.

## Examples

!include modules/level_set/level_set_examples.md start=example-list-begin end=example-list-end

## Level Set Module Tasks

The following tasks would make the module more useful for real-world applications:

- Set the tuning parameters ($\epsilon$, $\Delta\tau$, $\lambda$) automatically from the mesh and the
  velocity.
- Add stabilization methods such as Galerkin Least Squares [!cite](hughes1989VIII) and
  "shock/discontinuity capturing" [!cite](hughes1986beyond,shakib1991compressible).
- Add input syntax specific to level set problems, to make input files simpler to write.

## Objects, Actions, and Syntax

The following tables list the objects of the module with a brief description of each; select one to
see its page.

!syntax complete groups=LevelSetApp level=3

!bibtex bibliography
