# CommandLine

The CommandLine object is responsible for parsing and encapsulating the arguments
passed to the application via the command line. Normally developers and users
will +not+ interact with this object directly. Instead, arguments that appear
on the command line are normally spliced into the HIT parse tree when appropriate,
or are used to set [InputParameters.md] on the Application (MooseApp-derived) object
itself.

## Overriding Input File Syntax

When running multiple cases with similar input parameters, it can be convenient
to supply some arguments right on the command line. This is accomplished by
providing a fully-qualified name/value pair on the command line corresponding
to the parameter you wish to override or add.

For example given this snippet of an input file either one or both of these
parameters could be overridden from the command line with the syntax shown.
Entirely new sections can be constructed right on the command line if desired.

```
[Section]
  [object]
     some_parameter = foo
     another_parameter = bar
  []
[]


# On the command line
./MyApp-opt -i input.i Section/object/some_parameter=new_value
./MyApp-opt -i input.i Section/object/new_parameter=some_value
```

## Overriding MultiApp Syntax

Syntax from MultiApp files can be overridden as well. Since a single input file
can and is often used to spawn several SubApps a custom syntax was developed
to allow users to override one or more MultiApps or individual SubApps at a time.

Given the same input file syntax seen above see the syntax below for the various
ways in which SubApp syntax can be overridden or supplied on the command line.

```
[Multiapp]
  [sub_app_left]
    ...
  []

  [sub_app_right]
    ...
  []
[]

# Global MultApp Override
./MyApp-opt -i input.i :Section/object/some_parameter=new_value

# Whole MultiApp Override
./MyApp-opt -i input.i sub_app_left:Section/object/some_parameter=new_value

# Individual SubApp Override
./MyApp-opt -i input.i sub_app_left0:Section/object/some_parameter=new_value
                       sub_app_left1:Section/object/some_parameter=different_value
```

## Removing Input File Syntax

Command line overrides can change or add a parameter, but sometimes an input
file needs a parameter (or an entire block) taken out entirely, e.g. when reusing
a shared input file across several tests. Each `--remove-param` option takes exactly
one fully-qualified path, given in HIT syntax, and deletes the parameter or block
found at that path from the input file(s). The option may be repeated to remove
several paths.

```
[Section]
  [object]
     some_parameter = foo
     another_parameter = bar
  []
[]

# Removes 'some_parameter', which will fall back to its default value (or
# cause a "missing required parameter" error if the parameter is required
# and not supplied some other way)
./MyApp-opt -i input.i --remove-param Section/object/some_parameter

# Removes the entire 'object' block
./MyApp-opt -i input.i --remove-param Section/object

# Remove multiple paths by repeating the option
./MyApp-opt -i input.i --remove-param Section/object/some_parameter --remove-param Section/object/another_parameter
```

It is an error to attempt to remove a path that does not exist in the parsed
input. It is also an error to remove a path that is set on the command line,
including removing a block that contains a parameter set on the command line.

`--remove-param` given on the command line applies to the main application only.
To remove syntax from a sub-application, put it in that MultiApp's `cli_args`:

```
[MultiApps]
  [sub]
    type = TransientMultiApp
    input_files = 'sub.i'
    cli_args = '--remove-param;Section/object/some_parameter'
  []
[]
```

Note the `;`, which separates the option from its value within a single
`cli_args` entry.
