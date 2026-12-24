local region = 'north';
//    ^ definition.variable

local container(name) = { name: name };
//    ^ definition.function

{
  deployment(name):: { spec: container(name) },
//^ definition.method
//                           ^ reference.call
  main: std.join(',', [region]),
//          ^ reference.call
}
