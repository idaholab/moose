# Sets q_prime with SCMTriPowerAux, which assigns each assembly its own total power and radial
# profile, instead of the uniform q_prime of scm.i. The including input defines 'power' and
# 'profile' (one per assembly) and deactivates the ConstantIC of scm.i.
[AuxKernels]
  [q_prime_power]
    type = SCMTriPowerAux
    variable = q_prime
    power = ${power}
    filename = ${profile}
    execute_on = 'initial timestep_begin'
  []
[]
