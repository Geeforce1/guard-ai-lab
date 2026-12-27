# guard-ai-lab

Sandbox-repo til at udvikle og teste smartere vagt-AI (synsvinkel, dækning, hørelse, ammunition og reload), før koden flyttes ind i `agent-vita`.

## Kør test lokalt
```bash
gcc -O2 -Wall -Wextra src/guard_ai.c src/sim_test.c -lm -o sim_test
./sim_test
