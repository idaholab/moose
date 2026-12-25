# Materials System

The material system is the primary mechanism for defining spatially varying properties. The system
allows properties to be defined in a single object (a `Material`) and shared among the many other
systems such as the [Kernel](syntax/Kernels/index.md) or [BoundaryCondition](syntax/BCs/index.md)
systems. Material objects are designed to directly couple to solution variables as well as other
materials and therefore allow for capturing the true nonlinear behavior of the equations.

The material system relies on a producer/consumer relationship: `Material` objects +produce+
properties and other objects (including materials) +consume+ these properties.

The properties are produced on demand, thus the computed values are always up to date. For example, a
property that relies on a solution variable (e.g., thermal conductivity as function of temperature)
will be computed with the current temperature during the solve iterations, so the properties are
tightly coupled.

The material system supports the use of automatic differentiation for property calculations, as such
there are two approaches for producing and consuming properties: with and without automatic
differentiation. The following sections detail the producing and consuming properties using the
two approaches. To further understand automatic differentiation, please refer to the
[automatic_differentiation/index.md] page for more information.

The proceeding sections briefly describe the different aspects of a `Material` object for
producing and computing the properties as well as how other objects consume the properties. For an
example of how a `Material` object is created and used please refer to
[ex08_materials.md optional=True].

## Producing/Computing Properties

Properties must be produced by a `Material` object by declaring the property with one of two methods:

1. `declareProperty<TYPE>("property_name")` declares a property with a name "property_name" to be
   computed by the `Material` object.
1. `declareADProperty<TYPE>` declares a property with a name "property_name" to be
   computed by the `Material` object that will include automatic differentiation.

The `TYPE` is any valid C++ type such an `int` or `Real` or `std::vector<Real>`. The properties must
then be computed within the `computeQpProperties` method defined within the object.

The property name is an arbitrary name of the property, this name should be set such that it
corresponds to the value be computed (e.g., "diffusivity"). The name provided here is the same name
that will be used for consuming the property. More information on names is provided in
[#property-names] section below.

For example, consider a simulation that requires a diffusivity term. In the `Material` object
header a property is declared (in the C++ since) as follows.

!listing ex08_materials/include/materials/ExampleMaterial.h line=_diffusivity

All properties will either be a `MaterialProperty<TYPE>` or `ADMaterialProperty<TYPE>`
and must be a non-const reference. Again, the `TYPE` can be any C++ type. In this example, a scalar
`Real` number is being used.

In the source file the reference is initialized in the initialization list using the aforementioned
declare functions as follows. This declares the property (in the material property sense) to be
computed.

!listing ex08_materials/src/materials/ExampleMaterial.C line=_diffusivity(declare

The final step for producing a property is to compute the value. The computation occurs within a
`Material` object `computeQpProperties` method. As the method name suggests, the purpose of the
method is to compute the values of properties at a quadrature point. This method is a virtual method
that must be overridden. To do this, in the header the virtual method is declared (again in the C++
sense).

!listing ex08_materials/include/materials/ExampleMaterial.h line=computeQpProperties

In the source file the method is defined. For the current example this definition computes the
"diffusivity" as well another term, refer to [ex08_materials.md optional=True].

!listing ex08_materials/src/materials/ExampleMaterial.C start=ExampleMaterial::computeQpProperties

The purpose of the content of this method is to assign values for the properties at a quadrature
point. Recall that "_diffusivity" is a reference to a `MaterialProperty` type. The `MaterialProperty`
type is a container that stores the values of a property for each quadrature point. Therefore, this
container must be indexed by `_qp` to compute the value for a specific quadrature point.

!alert note
`ExampleMaterial` can call `isPropertyActive(_diffusivity.id())` in its `computeQpProperties` to
check whether this property is consumed during the run-time. This function provides a capability
of skipping evaluations of certain material properties within a material when such evaluations are
costly for performance optimization. MOOSE calls materials to do the evaluations when needed.
This `isPropertyActive` routine gives code developers a finer control on the material property
evaluation.

## Consuming Properties

Objects that require material properties consume them using one of two functions

1. `getMaterialProperty<TYPE>("property_name")` retrieves a property with a name "property_name" to be
   consumed by the object.
1. `getADMaterialProperty<TYPE>("property_name")` retrieves a property with a name "property_name" to be
   consumed by the object that will include automatic differentiation.

For an object to consume a property the same basic procedure is followed. First in the consuming
objects header file a `MaterialProperty` with the correct type (e.g., `Real` for the diffusivity
example) is declared (in the C++ sense) as follows. Notice, that the member variable is a +const+
reference. The const is important. Consuming objects cannot modify a property, it only uses the
property so it is marked to be constant.

!listing ex08_materials/include/kernels/ExampleDiffusion.h line=_diffusivity

In the source file the reference is initialized in the initialization list using the aforementioned
get methods. This method initializes the `_diffusivity` member variable to reference the
desired value of the property as computed by the material object.

!listing ex08_materials/src/kernels/ExampleDiffusion.C line=_diffusivity(get

The name used in the get method, "diffusivity", in this case is not arbitrary. This name corresponds
with the name used to declare the property in the material object.

!alert note title=The declare/get calls must correspond
If a material property is declared for automatic differentiation (AD) using `declareADProperty`
then it +must+ be consumed with the `getADMaterialProperty`. The same is true for non-automatic
differentiation; properties declared with `declareProperty` +must+ be consumed with the
`getMaterialProperty` method.

### Optional Properties

Objects can weakly couple to material properties that may or may not exist.

1. `getOptionalMaterialProperty<TYPE>("property_name")` retrieves an optional property with a name "property_name" to be consumed by the object.
1. `getOptionalADMaterialProperty<TYPE>("property_name")` retrieves an optional property with a name "property_name" to be consumed by the object that will include automatic differentiation.

This API returns a reference to an optional material property
(`OptionalMaterialProperty` or  `OptionalADMaterialProperty`). If the requested
property is not provided by any material this reference will evaluate to
`false`. It is the consuming object's responsibility to check for this before
accessing the material property data. Note that the state of the returned
reference is only finalized _after_ all materials have been constructed, so a
validity check must _not_ be made in the constructor of a material class but
either at time of first use in `computeQpProperties` or in `initialSetup`.

## Property Names id=property-names

When creating a Material object and declaring the properties that shall be computed, it is often
desirable to allow for the property name to be changed via the input file. This may be accomplished
by adding an input parameter for assigning the name. For example, considering the example above
the following code snippet adds an input parameter, "diffusivity_name", that allows the input
file to set the name of the diffusivity property, but by default the name remains "diffusivity".

```c++
params.addParam<MaterialPropertyName>("diffusivity_name", "diffusivity",
                                      "The name of the diffusivity material property.");
```

In the material object, the declare function is simply changed to use the parameter name rather
than string by itself. By default a property will be declared with the name "diffusivity".

!listing ex08_materials/src/materials/ExampleMaterial.C line=_diffusivity(declare replace=["diffusivity", "diffusivity_name"]

However, if the user wants to alter this name to something else, such as "not_diffusivity" then
the input parameter "diffusivity_name" is simply added to the input file block for the
material.

```text
[Materials]
  [example]
    type = ExampleMaterial
    diffusivity_name = not_diffusivity
  []
[]
```

On the consumer side, the get method will now be required to use the name "not_diffusivity" to
retrieve the property. Consuming objects can also use the same procedure to allow for custom
property names by adding a parameter and using the parameter name in the get method in the same
fashion.


## Default Material Properties

The `MaterialPropertyName` input parameter also provides the ability to set default values for scalar
(`Real`) properties. In the above example, the input file can use number or
parsed function (see [MooseParsedFunction.md]) to define a the property value. For example, the input
snippet above could set a constant value.

```text
[Materials]
  [example]
    type = ExampleMaterial
    diffusivity_name = 12345
  []
[]
```

## Stateful Material Properties

In general properties are computed on demand and not stored. However, in some cases values of
material properties from a previous timestep may be required. To access properties two
methods exist:

- `getMaterialPropertyOld<TYPE>` returns a reference to the property from the previous timestep.
- `getMaterialPropertyOlder<TYPE>` returns a reference to the property from two timesteps before the
  current.

This is often referred to as a "state" variable, in MOOSE we refer to them as "stateful material
properties." As stated, material properties are usually computed on demand.


!alert warning title=Stateful properties will increase memory use
When a stateful property is requested through one of the above methods this is no longer the
case. When it is computed the value is also stored for every quadrature point on every element. As
such, stateful properties can become memory intensive, especially if the property being stored is a
vector or tensor value.

## Material Property Output

Output of `Material` properties is enabled by setting the "outputs" parameter. The following example
creates two additional variables called "mat1" and "mat2" that will show up in the output file. In this
example, the `exodus` name is a special keyword used to signal to MOOSE that the material properties
should be outputted to the output object created when setting `Outputs/exodus=true`.

!listing output_block.i block=Materials Outputs

If multiple output objects exist in the `[Outputs]` block, one or more names can be provided to the
"outputs" parameter. Alternatively, the reserved output name `all` can be used to output the material
property to all output objects in the `[Outputs]` block, while the reserved output name `none` can be
used to prevent the material property from being outputted to any output object. If `all` or `none`
is specified in the outputs parameter, no other additional names should be specified. In the following
example, data from `block_1` will be outputted to both `exodus1` and `exodus2` output [Exodus.md] objects,
while `block_2` will only be outputted to the `exodus2` object.

!listing output_multiple_files.i block=Materials Outputs

`Material` properties can be of arbitrary (C++) type, but not all types can be output. The following
table lists the types of properties that are available for automatic output.

| Type | AuxKernel | Variable Name(s) |
| :- | :- | :- |
| Real | `MaterialRealAux` | prop |
| RealVectorValue | `MaterialRealVectorValueAux` | prop_1, prop_2, and prop_3 |
| RealTensorValue | `MaterialRealTensorValueAux` | prop_11, prop_12, prop_13, prop_21, etc. |

## Material sorting

Materials are sorted such that one material may consume a property produced by
another material and know that the consumed property will be up-to-date,
e.g. the producer material will execute before the consumer material. If a
cyclic dependency is detected between two materials, then MOOSE will produce an
error.

## Functor Material Properties id=functor-props

Functor materials are a special kind of materials used for on-the-fly material property evaluation.
Please refer to the [syntax page for FunctorMaterials](FunctorMaterials/index.md) for more information.

## Advanced Topics

### Evaluation of Material Properties on Element Faces id=evaluation-of-material-properties-on-element-faces

In a discontinuous Galerkin (DG) method, the numerical flux may require material properties
on both sides of nearly every internal face. A continuous Galerkin (CG) formulation with
interface terms may require certain material properties only on selected internal sidesets.
For example, in a cohesive zone model, the displacement can be continuous within each grain
and discontinuous across grain boundaries.

An *internal side* is a face shared by two neighboring elements. An *internal sideset* is a
collection of internal sides identified by a boundary ID. Let $\mathcal{F}_h^{\mathrm{int}}$
denote the set of all internal faces of a mesh $\mathcal{T}_h$. An internal sideset
$\mathcal{F}_h^\Gamma$ satisfies

!equation
\mathcal{F}_h^\Gamma \subseteq \mathcal{F}_h^{\mathrm{int}}.

A [DGKernel](syntax/DGKernels/index.md) and an [InterfaceKernel](syntax/InterfaceKernels/index.md)
can act on the same face. For the interface kernel, the element side carrying the boundary ID
is the *primary* side. The DG kernel may visit the face with the element and neighbor reversed.

The following sections describe standard finite element materials evaluated on the CPU.

#### Block-restricted materials

A block-restricted material can supply properties in the interior and on the faces of elements
in the selected blocks. For a material named `material` in the input file, MOOSE creates
three copies that evaluate properties at the corresponding quadrature points.

| Material copy | Evaluation location | `_bnd` | `_neighbor` |
| :- | :- | :- | :- |
| `material` | Element interior | `false` | `false` |
| `material_face` | Element face | `true` | `false` |
| `material_neighbor` | Neighbor face | `true` | `true` |

For properties needed only in the element interior, guard their declaration and computation
with `if (!_bnd)`.

#### Boundary-restricted materials id=boundary-materials-on-internal-sidesets

A material restricted by [!param](/Materials/ADParsedMaterial/boundary) supplies properties
only on the specified sidesets. MOOSE creates a copy for each requested side and no volume
copy. The `neighbor` and `both` options require an internal sideset.

| [!param](/Materials/ADParsedMaterial/boundary_side) | Primary side | Neighbor side |
| :- | :- | :- |
| `primary` (default) | Yes | No |
| `neighbor` | No | Yes |
| `both` | Yes | Yes |

In this example, the gas side carries the boundary ID. The solid reaction rate uses the value of
`w` on the neighboring solid element.

!listing test/tests/interfacekernels/nonconforming/fine_primary.i block=Materials/solid_rate

#### Material property access and storage

`DGKernel` and `InterfaceKernel` use the same accessors and storage on each side. They differ
in which materials MOOSE evaluates during reinitialization. The table lists the accessors for
non-AD properties and the corresponding `MaterialPropertyStorage` members of `FEProblemBase`.

| Consumer | Evaluation location | Material provider | Accessor | Storage |
| :- | :- | :- | :- | :- |
| `Kernel` | Element interior | Block-restricted | `getMaterialProperty` | `_material_props` |
| `IntegratedBC` | Element face | Block- or boundary-restricted | `getMaterialProperty` | `_bnd_material_props` |
| `DGKernel` | Element face | Block-restricted | `getMaterialProperty` | `_bnd_material_props` |
| `DGKernel` | Neighbor face | Block-restricted | `getNeighborMaterialProperty` | `_neighbor_material_props` |
| `InterfaceKernel` | Primary face | Block- or boundary-restricted | `getMaterialProperty` | `_bnd_material_props` |
| `InterfaceKernel` | Neighbor face | Block- or boundary-restricted | `getNeighborMaterialProperty` | `_neighbor_material_props` |
| `InterfaceKernel` | Interface | `InterfaceMaterial` | `getMaterialProperty` | `_bnd_material_props` |

Each `MaterialPropertyStorage` maintains stateful properties and provides one `MaterialData`
object per thread. A material declares a property and a consumer obtains a reference to it
through the same `MaterialData` object. Reinitialization fills in the values at the current
quadrature points.

Objects such as [DomainUserObject](syntax/UserObjects/index.md#domain-user-object-side-execution)
use `ThreeMaterialPropertyInterface` to access all three locations. They use `getMaterialProperty`
for the element interior, `getFaceMaterialProperty` for the element face, and
`getNeighborMaterialProperty` for the neighbor face.

#### Material evaluation on internal sides and sidesets

For a DG kernel, MOOSE evaluates only block-restricted materials on both sides of the face,
even when the face belongs to a sideset. For an interface kernel, MOOSE evaluates the
block-restricted materials on each side before the boundary-restricted materials for that
side. A boundary-restricted material can therefore depend on a block-restricted material
on the same side. If both materials compute a property with the same name on that side,
the boundary-restricted value takes precedence during interface evaluation.

For example, suppose the two kernels use the same orientation. Block-restricted materials
supply a stateless property `k` with values 10 on the primary face and 20 on the neighbor face.
Now add a [GenericConstantMaterial](GenericConstantMaterial.md) on the sideset that supplies
`k = 200` with [!param](/Materials/GenericConstantMaterial/boundary_side) set to `neighbor`.
Only the interface kernel reads the new neighbor value.

| Consumer | Accessor | Without the boundary material | With the boundary material |
| :- | :- | -: | -: |
| `DGKernel` | `getMaterialProperty<Real>("k")` | 10 | 10 |
| `DGKernel` | `getNeighborMaterialProperty<Real>("k")` | 20 | 20 |
| `InterfaceKernel` | `getMaterialProperty<Real>("k")` | 10 | 10 |
| `InterfaceKernel` | `getNeighborMaterialProperty<Real>("k")` | 20 | 200 |

#### Stateful properties on faces

The primary and neighbor faces use separate storage and can maintain independent histories.
Within each storage, block- and boundary-restricted materials share the history of a given
property on the same element and local side, regardless of the boundary ID.
Use distinct property names for independent values or histories on the same side.
Stateful boundary-restricted materials on the neighbor side require a fixed, conforming interface.

### Interface Material Objects id=interface-material-objects

Set [!param](/Materials/ADParsedMaterial/boundary_side) to `both` to evaluate a constitutive
model independently on each side. The two copies use the same property names but each uses
its own side's inputs.

Use an `InterfaceMaterial` to compute a quantity that depends on both sides, such as a cohesive
traction computed from the displacement jump. MOOSE evaluates the `InterfaceMaterial` after
the materials on both sides. An interface kernel reads the resulting property with
`getMaterialProperty`.

### Discrete Material Objects

A "[Discrete](http://www.dictionary.com/browse/discrete)" `Material` is an object that may be
detached from MOOSE and computed explicitly from other objects. An object inheriting from
[MaterialPropertyInterface](https://mooseframework.inl.gov/docs/doxygen/moose/classMaterialPropertyInterface.html)
may explicitly call the compute methods of a `Material` object via the `getMaterial` method.

The following should be considered when computing `Material` properties explicitly.

- It is possible to disable the automatic computation of a `Material` object by MOOSE by setting
  the `compute=false` parameter.
- When `compute=false` is set the compute method (`computeQpProperties`) is +not+ called by MOOSE,
  instead it must be called explicitly in your application using the `computeProperties` method
  that accepts a quadrature point index.
- When `compute=false` an additional method should be defined, `resetQpProperties`, which sets the
  properties to a safe value (e.g., 0) for later calls to the compute method. Not doing this can
  lead to erroneous material properties values.

The original intent for this functionality was to enable to ability for material properties to be
computed via iteration by another object, as in the following example. First, consider define a
material (`RecomputeMaterial`) that computes the value of a function and its derivative.

!equation
f(p) = p^2v

and

!equation
f'(p) = 2pv,

where v is known value and not a function of p. The following is the compute portion of this object.

!listing RecomputeMaterial.C start=MOOSEDOCS_START include-start=False

Second, define another material (`NewtonMaterial`) that computes the value of $p: f(p)=0$ using
Newton iterations. This material declares a material property (`_p`) which is what is solved for by
iterating on the material properties containing `f` and `f'` from `RecomputeMaterial`. The
`_discrete` member is a reference to a `Material` object retrieved with `getMaterial`.

!listing NewtonMaterial.C start=MOOSEDOCS_START include-start=False

To create and use a "Discrete" `Material` use the following to guide the process.

1. Create a `Material` object by, in typical MOOSE fashion, inheriting from the `Material` object in
   your own application.
1. In your input file, set `compute=false` for this new object.
1. From within another object (e.g., another Material) that inherits from `MaterialPropertyInterface`
   call the `getMaterial` method. Note, this method returns a reference to a `Material` object, be
   sure to include `&` when calling or declaring the variable.
1. When needed, call the `computeProperties` method of the `Material` being sure to provide the
   current quadrature point index to the method (`_qp` in most cases).


!syntax list /Materials objects=True actions=False subsystems=False

!syntax list /Materials objects=False actions=False subsystems=True

!syntax list /Materials objects=False actions=True subsystems=False
