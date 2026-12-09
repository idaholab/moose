# Sets q_prime with SCMTriPowerIC, which assigns each assembly its own total power and radial
# profile, instead of the uniform q_prime of scm.i. The including input defines 'power' and
# 'profile' (one per assembly) and deactivates the ConstantIC of scm.i.
[ICs]
  [q_prime_power]
    type = SCMTriPowerIC
    variable = q_prime
    power = ${power}
    filename = ${profile}
  []
[]
