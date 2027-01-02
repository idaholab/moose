# The signed distance of a slotted disk of radius 0.15 about (0.5, 0.75) with a slot 0.05 wide and 0.25 deep,
# at a point in the slot, in the disk beside the slot, above the disk, and in the disk beyond the slot's end.
[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 1
  ny = 1
[]

[Problem]
  solve = false
[]

[Functions/disk]
  type = LevelSetSlottedDisk
  radius = 0.15
  slot_width = 0.05
  slot_depth = 0.25
[]

[Postprocessors]
  # In the slot, 0.025 from its walls
  [slot]
    type = FunctionValuePostprocessor
    function = disk
    point = '0.5 0.75 0'
  []
  # In the disk beside the slot, 0.05 from the disk's edge
  [beside]
    type = FunctionValuePostprocessor
    function = disk
    point = '0.4 0.75 0'
  []
  # Above the disk, 0.05 from its edge
  [above]
    type = FunctionValuePostprocessor
    function = disk
    point = '0.5 0.95 0'
  []
  # In the disk beyond the end of the slot, 0.025 from the slot's end
  [beyond]
    type = FunctionValuePostprocessor
    function = disk
    point = '0.5 0.875 0'
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
