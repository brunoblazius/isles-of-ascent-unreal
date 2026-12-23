# Gráficos e qualidade

O jogo usa os quatro níveis de qualidade do Unreal (Configurações → Qualidade gráfica: Baixa, Média, Alta, Épica).

## Primeira vez que o jogo abre

Na primeira vez em cada máquina, o menu principal roda o teste de desempenho do Unreal (`RunHardwareBenchmark`) e escolhe
a qualidade sozinho. O resultado fica salvo nas configurações do jogador, então o teste não roda de novo; o jogador pode
trocar a qualidade quando quiser. No editor (Play) o teste não roda.

## Baixa (para máquinas fracas, como o MacBook Air M1)

Ajustada em `Config/DefaultScalability.ini` (só as chaves abaixo; o resto é a Baixa do Unreal):

| O quê | Baixa do Unreal | Baixa do jogo | Por quê |
|---|---|---|---|
| Resolução de renderização | 50% | 65% (TSR amplia) | 50% fica borrado demais |
| Luz global e reflexos (Lumen) | desligados | desligados | É o que mais pesa |
| Sombras | nenhuma | sombras virtuais no menor detalhe | Sem sombra o mundo fica sem chão |
| Grama | nenhuma | 30% | A ilha precisa de grama |
| Plantas (foliage) | nenhuma | 35% | Idem |
| Distância de visão | 40% | 50% | |
| Luz do céu | 80% | 100% | Sem Lumen, a sombra fica escura demais |
| Memória de texturas | 400 MB | 600 MB | Cabe em 8 GB de memória compartilhada |

As sombras virtuais não podem ser trocadas pelas clássicas por aqui: o projeto as fixa nas configurações de renderização.

Comparação (mesmo lugar): `production/qa/evidence/graficos-epica.png` e `graficos-baixa.png`.

## Mac

A versão para Mac só pode ser montada num Mac com Xcode e o Unreal 5.8. O projeto já tem Metal SM6 como alvo.
Ainda não foi medido num MacBook Air M1 de verdade.
