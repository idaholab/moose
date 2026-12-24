# SWELongitudeLatitudeImageSubdomainGenerator

!syntax description /Mesh/SWELongitudeLatitudeImageSubdomainGenerator

This is the counterpart of [ImageSubdomainGenerator.md] for a mesh of the Earth's surface in the
Earth-centered Earth-fixed frame ($+x$ through the Greenwich meridian on the equator, $+y$ through
$90^\circ$ east, $+z$ through the north pole). The image is sampled at the east longitude and
latitude of each element centroid, see [SWELongitudeLatitudeFunction.md]. By default the image
covers the whole globe, from $-180^\circ$ to $180^\circ$ in longitude and from $-90^\circ$ to
$90^\circ$ in latitude.

With [!param](/Mesh/SWELongitudeLatitudeImageSubdomainGenerator/threshold), pixels at or above
the threshold give the subdomain ID
[!param](/Mesh/SWELongitudeLatitudeImageSubdomainGenerator/upper_value) and the others
[!param](/Mesh/SWELongitudeLatitudeImageSubdomainGenerator/lower_value). The ocean tide example
separates the ocean from the land in this way, using an image of the bed elevation in which sea
level has the pixel value 11000:

!listing modules/shallow_water/examples/ocean_tide/ocean_tide_base.i block=Mesh

On a refined mesh the image is sampled at the active elements, and each parent element takes the
smallest subdomain ID among its active descendants. The graded ocean tide example uses the
generator in this way, first to mark the elements to refine toward shallow water and the coast
and then to separate the ocean from the land on the refined mesh:

!listing modules/shallow_water/examples/ocean_tide/ocean_tide_graded.i block=Mesh

!syntax parameters /Mesh/SWELongitudeLatitudeImageSubdomainGenerator

!syntax inputs /Mesh/SWELongitudeLatitudeImageSubdomainGenerator

!syntax children /Mesh/SWELongitudeLatitudeImageSubdomainGenerator
