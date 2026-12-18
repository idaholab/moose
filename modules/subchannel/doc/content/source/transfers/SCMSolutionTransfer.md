# SCMSolutionTransfer

!syntax description /Transfers/SCMSolutionTransfer

## Overview

!! Intentional comment to provide extra spacing

This class transfers either subchannel-associated or pin-associated variables to the visualization
mesh. Use `transfer_type = subchannel` for channel-centered fields and `transfer_type = pin` for
pin-centered fields.

For a core built with [SCMTriCoreMeshGenerator.md] or [SCMQuadCoreMeshGenerator.md], the
visualization mesh must be a 3D visualization core with the same pattern and pitch. Each node of the
visualization mesh receives the solution of the assembly given by the `assembly_id` of its elements.

!syntax parameters /Transfers/SCMSolutionTransfer

!syntax inputs /Transfers/SCMSolutionTransfer

!syntax children /Transfers/SCMSolutionTransfer
