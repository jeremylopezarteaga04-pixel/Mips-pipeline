# Simulador MIPS con Pipeline de 5 etapas

Proyecto en C de un simulador MIPS de 32 bits con arquitectura Harvard y pipeline de 5 etapas.

## Etapas implementadas
1. Instruction Fetch + Program Counter
2. Instruction Decode
3. ALU / Execute
4. Memory
5. Write Back

## ISA implementada
`add`, `sub`, `addi`, `and`, `or`, `nor`, `xor`, `lw`, `sw`, `beq`, `bne`, `j`, `jr`.

## Características
- Memoria de instrucciones y memoria de datos separadas (Harvard).
- Registros intermedios IF/ID, ID/EX, EX/MEM y MEM/WB.
- Forwarding para dependencias de datos.
- Stall para hazard load-use.
- Flush para branch y jump.
- Protección del registro `$zero`.
- Validación de accesos de memoria alineados y dentro de rango.
- Unit tests para las 5 etapas.
- Test integral con vectores de prueba.

## Compilar
```bash
make
./simulador
```

## Ejecutar pruebas
```bash
make test
```

## Diagramas
### Diagrama del sistema
![Diagrama del sistema](diagrama_sistema.png)

### Diagrama de subfunciones
![Diagrama de subfunciones](diagrama_subfunciones.png)
