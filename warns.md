# TABLE

| Done | Level | Severity | Message Format | Reason |
| :--- | :--- | :--- | :--- | :--- |
| Done | ERROR | Red | Unexpected character: '%' | Invalid symbol in expression. |
| Done | ERROR | Red | Unknown function: 'sinh()' | Function not implemented. |
| Done | ERROR | Red | Expected expression after '+' operator | "Incomplete math (e.g. "4 +"). |
| Done | ERROR | Red | "Invalid argument count for 'pow()': expected 2, got 1" | Incorrect function usage. |
| | ERROR | Red | Undefined variable: 'x_offset' | Used a variable that doesn't exist. |
| | ERROR | Red | Non-existent target: 'btn_launch' | ID reference is invalid. |
| | ERROR | Red | Division by zero detected | Static math check found / 0. |
| | ERROR | Red | "Type mismatch: Default value is incompatible with ""Enum""" | Config data type violation. |
| Done | WARN+ | Orange | "Duplicate definition: Button ""btn_1"" already exists" | Overwriting an existing object. |
| | WARN+ | Orange | "Unreachable state: condition ""1"" is always true" | Logic hides subsequent states. |
| | WARN+ | Orange | "Missing default state: no ""always true"" condition found" | Logic might result in no state. |
| Done | WARN+ | Orange | Infinite process: endCondition is impossible to meet | Process will run forever. |
| | WARN+ | Orange | Dead process: start and end conditions are identical | Process will never trigger. |
| Done | WARN+ | Orange | Conflicting flags: 'Static' and 'Input' are incompatible | Logic contradiction. |
| | WARN | Yellow | Unused variable: 'temp_x' | Defined but never referenced. |
| | WARN | Yellow | Precision risk: Using '=' comparison between doubles | Floating point math danger. |
| Done | WARN | Yellow | "Constant condition: always false ""0""" | Logic branch is disabled. |
