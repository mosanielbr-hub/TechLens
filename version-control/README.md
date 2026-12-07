# Histórico dos binários do FIRA-Vision

O FIRA-Vision é um projeto comunitário baseado no HackyLens. O HackyLens é mantido por aztechell e colaboradores e distribuído sob a licença MIT; os avisos originais de direitos autorais e licença foram preservados. O driver do sensor GC0328 possui licença Apache 2.0 (consulte `firmware/third_party/gc0328/LICENSE`). Os demais componentes incorporados mantêm seus próprios avisos.

## Arquivo de versões

Cada imagem de firmware testada ou candidata a lançamento deve permanecer nesta pasta, com uma entrada correspondente abaixo. Não substitua versões anteriores: adicione um arquivo com data, hash SHA-256, perfil de compilação, revisão do código-fonte e resultado do teste em hardware.

| Arquivo | SHA-256 | Observações |
| --- | --- | --- |
| `hackylens-camera-ok-2026-12-07.bin` | `e83728b70b4449c13e27c3f8cba10111bbb51c68419f6da3704dd90819453273` | HackyLens 0.9.0. Relatado como gravado e funcional na HUSKYLENS SEN0305; barramento do sensor I²C2 em `0x21`, registrador de orientação GC0328 `0x17 = 0x14`; a pré-visualização CAMERA iniciou e capturou 32 quadros. Não inclui o modo CORRIDA. |
| `fira-vision-corrida-2026-12-07.bin` | `14ce8bda7fbd279c0ee3f709644b5dc2aabad7ba9130779c0ccdb13cd1a8ab51` | Compilação FIRA-Vision, perfil `hackylens-full-gc0328`, inclui CORRIDA e alterações no armazenamento interno UserFS de modelos. Compilada e validada localmente; não foi gravada nem testada em hardware. |

A primeira imagem é mantida como referência funcional. A segunda é uma compilação nova ainda não testada no dispositivo; compilar não comprova compatibilidade com o hardware.
