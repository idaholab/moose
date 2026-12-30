[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[MultiApps]
  [first]
    type = FullSolveMultiApp
    input_files = sub.i
    max_procs_per_app = 1
  []
  [second]
    type = FullSolveMultiApp
    input_files = sub.i
    non_overlapping_ranks = true
  []
[]
