# Isles of Ascent

Survival co-op de 1 a 4 jogadores em Unreal Engine 5.8 com C++. **Responda sempre em português.**

O projeto usa os agentes e comandos do [Claude Code Game Studios](https://github.com/Donchitos/Claude-Code-Game-Studios)
(v1.3.0), instalados **sem hooks e sem as permissões do template**: o jeito de trabalhar deste projeto vale
sobre as regras do template (ver "Como trabalhamos").

## Tecnologia

- **Engine**: Unreal Engine 5.8, C++ (módulo `Source/IslesOfAscent`), Blueprints e Data Assets em `Content/IoA/`
- **Rede**: listen server, replicação nativa do Unreal
- **Arte**: Blender (`blender/`), exportação FBX com `FBX_SCALE_NONE`; animações do Mixamo com retarget para o Manny
- **Controle de versão**: Git + LFS, uma branch por recurso, merge na `main`
- **Build**: `project.yaml` → `commands.build` (feche o editor antes; com só `.cpp` alterado, Live Coding basta)

## Documentos do jogo

- `Docs/` — documentos de design e técnicos de cada sistema (ex.: `Docs/Armas.md`)
- `Isles_of_Ascent_Plano.pdf` — a Bíblia do Jogo (fases e roadmap)
- `Docs/engine-reference/unreal/` — referência do UE 5.8: **consulte antes de usar uma API recente**
- `design/` e `production/` — usados pelos comandos do estúdio (GDDs, sprints, marcos)

## Engine Version Reference

@Docs/engine-reference/unreal/VERSION.md

## Como trabalhamos

- Compilar, reabrir o editor, rodar scripts, MCPs (Unreal, Blender) e testes no Play: **sem pedir licença**.
- Escrever e editar arquivos do projeto para a tarefa pedida: sem pedir licença para cada arquivo
  (isto substitui o "May I write this to [filepath]?" das regras do template).
- **Commit, push e merge só quando o usuário pedir.** Apagar arquivos que não criamos: perguntar antes.
- Modo teste (`IoA.AutoPlay 1`, `IoA.TestSaves 1`) só durante testes; voltar para 0 no fim.
- Decisões de design que mudam o jogo: apresentar opções e deixar o usuário escolher.

## Agentes e comandos do estúdio

- 39 agentes em `.claude/agents/` (os de Unreal: `unreal-specialist`, `ue-replication-specialist`,
  `ue-blueprint-specialist`, `ue-umg-specialist`, `ue-gas-specialist`).
- 76 comandos em `.claude/skills/`. Úteis para este projeto: `/next-step`, `/brainstorm`, `/design-system`,
  `/quick-design`, `/sprint-plan`, `/balance-check`, `/playtest-report`, `/bug-report`, `/scope-check`,
  `/tech-debt`, `/project-stage-detect`, `/adopt`.
- O `/code-review` do template foi renomeado para `/studio-code-review` (revisão de arquitetura), para não
  esconder o `/code-review` do Claude Code.
- Configuração do estúdio: `project.yaml` (fonte da verdade); `.claude/docs/technical-preferences.md` é legado.

## Coordination Rules

@.claude/docs/coordination-rules.md

## Coding Standards

@.claude/docs/coding-standards.md
