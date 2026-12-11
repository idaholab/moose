# The ducted mixed core of core_mixed.i, transferring its solution onto the 3D visualization core
# of viz.i
!include core_mixed.i

[MultiApps]
  [viz]
    type = FullSolveMultiApp
    input_files = viz.i
    execute_on = final
    # SCMSolutionTransfer sets only the target nodes owned by processor 0 (#34503)
    max_procs_per_app = 1
  []
[]

[Transfers]
  [subchannel_transfer]
    type = SCMSolutionTransfer
    to_multi_app = viz
    variable = T
  []
  [pin_transfer]
    type = SCMSolutionTransfer
    transfer_type = pin
    to_multi_app = viz
    variable = Tpin
  []
[]
