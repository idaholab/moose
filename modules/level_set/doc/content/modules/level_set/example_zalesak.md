# Zalesak's Disk

The slotted disk of [!cite](zalesak1979fully) tests how well a method keeps sharp corners. A disk of
radius 0.15 at $(0.5, 0.75)$ in $\Omega = [0,1]^2$, with a slot 0.05 wide cut 0.25 up from its bottom
edge ([LevelSetSlottedDisk](/LevelSetSlottedDisk.md)), turns once about the center of the square with
the velocity $\vec{v} = 2\pi(0.5 - y, x - 0.5)$ and returns to its original position at $t = 1$. The
mesh is 128 by 128 elements, so the slot is 6.4 elements wide. The input files are in
`modules/level_set/examples/zalesak_disk`.

`zalesak_disk.i` solves the level set equation alone, from a smoothed profile of the disk's signed
distance with $\epsilon = 0.75h$, and $u_h = 0$ on the walls, which the disk never comes near.

!listing modules/level_set/examples/zalesak_disk/zalesak_disk.i block=Functions Kernels BCs
         id=zalesak_plain link=False
         caption=The initial profile, kernels and boundary conditions of `zalesak_disk.i`.

`zalesak_disk_reinit.i` adds SUPG stabilization and re-initializes $u_h$ after each time step as in
the [circle example](level_set/example_circle.md), here with $\epsilon = h/2$.

!listing modules/level_set/examples/zalesak_disk/zalesak_disk_reinit.i block=Kernels MultiApps
         id=zalesak_reinit link=False
         caption=The kernels and re-initialization sub-application of `zalesak_disk_reinit.i`.

!listing modules/level_set/examples/zalesak_disk/zalesak_disk_reinit_sub.i block=Kernels UserObjects
         id=zalesak_reinit_sub link=False
         caption=The kernels and interface normal of `zalesak_disk_reinit_sub.i`.

`zalesak_disk_monolithic.i` solves the monolithic conservative level set of
[!cite](quezada2019monolithic), with $\epsilon = 1.5h$. A boundary condition completes the advection
where the flow crosses the boundary.

!listing modules/level_set/examples/zalesak_disk/zalesak_disk_monolithic.i block=FunctorMaterials BCs UserObjects Kernels
         id=zalesak_monolithic link=False
         caption=The velocity, boundary condition, interface normal and kernels of `zalesak_disk_monolithic.i`.

## Results

!table id=zalesak_results caption=The error of each method on the 128 by 128 mesh: the area where the
       computed and exact disks differ (% of the disk's area), the change in the computed area at
       $t = 1$ and its largest change (%), and the range of $u_h$ (not given for the monolithic
       method, whose $u_h$ is a distance).
| Method | Error, $t = 0.5$ | Error, $t = 1$ | Area change | Largest area change | Range of $u_h$ |
| :- | -: | -: | -: | -: | :-: |
| Level set | 4.0 | 6.2 | 0.58 | 0.61 | $-0.18$ to 1.20 |
| SUPG and reinitialization | 1.8 | 2.8 | 0.64 | 0.71 | $-0.02$ to 1.03 |
| Monolithic | 1.7 | 2.1 | 0.09 | 0.11 | - |

!media level_set/example_zalesak_disk_area.png
       id=zalesak_area
       style=width:60%;margin-left:auto;margin-right:auto;
       caption=The change in the area of the computed disk.

All three methods keep the slot open and the area within 1%. The level set equation alone returns
the disk within 6.2%, with ripples that trail it and roughen its edge. Reinitialization rounds the
corners slightly; the disk returns within 2.8%, but its area grows steadily, by 0.64% at the end. The
monolithic method returns the disk within 2.1%, with its area within 0.11% throughout.

!bibtex bibliography
