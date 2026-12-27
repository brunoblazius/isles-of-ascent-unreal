# Grama que se abre

A grama se afasta e deita em volta de quem passa: jogadores e animais. É só visual, em cada máquina.

- `UIoAGrassBend` (subsistema do mundo) escreve a cada quadro, em `MPC_Grama` (`Pe0` a `Pe3`), o pé e o raio dos 4 personagens
  mais próximos da câmera, até 35 m. `IoA.GrassBend 0` desliga.
- `MF_Grama_Abre` soma o desvio ao vento nos três materiais: `M_GrassCard`, `M_Grass` e `M_ForestGrass`. Este último é uma
  cópia do material do pacote StyleHex, que ficou intacto; `MI_ForestGrass` agora herda de `MI_ForestGrass_Base`.
- Refazer ou ajustar força e alcance: `SourceArt/Terreno/grama_material.py` (30 cm para o lado, 55% para baixo).
- Raio: largura do personagem mais 35 cm (`Reach`).
- A função sozinha acusa um erro de "Pixel shader" na miniatura; é só a miniatura, os materiais compilam.
- Custo medido em 27/12/2026: dentro da margem de erro da medição (menos de 0,2 ms por quadro) neste PC. MacBook não medido.
