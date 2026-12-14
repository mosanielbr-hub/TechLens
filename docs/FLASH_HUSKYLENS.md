# Gravar o firmware na HUSKYLENS SEN0305

Este procedimento grava o firmware compilado para a HUSKYLENS original com
processador Kendryte K210 (placa `huskylens-sen0305`). **Não é um procedimento
para o ESP32-S3**: o ESP32-S3 do TechLens usa MicroPython e não recebe este
arquivo `.bin`.

> **Atenção:** gravar firmware altera a memória flash da câmera. Use somente
> um binário gerado pelo workflow oficial do repositório para o alvo
> `HUSKYLENS-SEN0305-K210`. Não use imagens destinadas à Maix Cube ou a outras
> placas. Sempre que possível, mantenha um backup do firmware original antes
> da primeira gravação.

## 1. Requisitos

- HUSKYLENS SEN0305 conectada ao computador por USB.
- Windows 10/11 com Python instalado e disponível como comando `python`.
- Driver USB-serial da câmera instalado.
- Repositório TechLens clonado.
- `pyserial` instalado.
- Artefato `hackylens-full.bin` extraído de uma execução bem-sucedida do
  workflow **Build TechLens Firmware**, job **HUSKYLENS SEN0305 (K210)**.
- ISP stub presente no repositório em
  `isp_stub/isp_prog_huskylens.bin`.

## 2. Preparar o ambiente

Abra o PowerShell na pasta do repositório. Instale a dependência serial:

```powershell
python -m pip install pyserial
```

Confirme que a ferramenta reconhece a câmera:

```powershell
python tools/hkflash.py list
```

Anote a porta COM apresentada (por exemplo, `COM3`). Feche Thonny, monitores
seriais e qualquer outro programa que esteja usando essa porta.

## 3. Preparar o arquivo de firmware

Baixe o artefato da execução aprovada do GitHub Actions:

1. Abra **Actions → Build TechLens Firmware** no repositório.
2. Selecione a execução correspondente ao commit que deseja instalar.
3. Confirme que o job **HUSKYLENS SEN0305 (K210)** terminou com
   `success`.
4. Na seção **Artifacts**, baixe o pacote `techlens-huskylens-k210-...`.
5. Extraia o ZIP e coloque `hackylens-full.bin` na raiz do repositório,
   ao lado da pasta `tools`.

Antes de gravar, confirme que o arquivo existe:

```powershell
Test-Path .\\hackylens-full.bin
```

O resultado esperado é `True`. Use o hash publicado nos logs/arquivos de
informação da mesma execução para conferir que o binário não foi trocado.

## 4. Gravar

Com a câmera conectada e a porta COM identificada, execute na raiz do
repositório (substitua `COM3` pela porta encontrada no seu computador):

```powershell
python tools/hkflash.py flash ".\\hackylens-full.bin" --board huskylens-sen0305 --port COM3 --allow-missing-sidecar
```

O perfil `huskylens-sen0305` seleciona automaticamente os parâmetros de
programação definidos em `boards/huskylens-sen0305/board.toml`, incluindo o
procedimento de entrada no BootROM, o ISP stub e as taxas de comunicação.
A opção `--allow-missing-sidecar` é necessária quando o artefato baixado não
inclui o arquivo JSON de metadados ao lado do `.bin`; o gravador ainda valida
o tamanho e os limites da partição definidos para a placa.

**Não acrescente `--erase` ao comando normal.** O fluxo normal do uploader
não executa um apagamento explícito separado. Também não use `--verify` como
garantia de leitura de retorno: o ISP stub desta placa não implementa comando
de leitura da flash para readback.

Aguarde o gravador indicar que a operação terminou e reinicie a câmera se ela
não reiniciar automaticamente. Não desconecte o cabo durante a gravação.

## 5. Se a câmera não entrar no BootROM

- Confirme que selecionou a porta COM da HUSKYLENS, não outra placa.
- Feche qualquer programa que esteja usando a porta.
- Tente novamente com a câmera conectada diretamente a uma porta USB do PC.
- Se necessário, use o modo manual documentado pela ferramenta:

```powershell
python tools/hkflash.py flash ".\\hackylens-full.bin" --board huskylens-sen0305 --port COM3 --manual --allow-missing-sidecar
```

No modo manual, siga a solicitação exibida no terminal para colocar a câmera
em modo de gravação antes de continuar.

## 6. Depois da gravação

Confirme que a HUSKYLENS inicia normalmente e teste a interface e os modos
necessários. Para o projeto TechLens, confira especialmente o modo Corrida e
a comunicação UART com o ESP32-S3.

O ESP32-S3 não precisa ser regravado com um firmware C/C++ para atualizar a
interface ou o processamento da HUSKYLENS. Ele executa o software MicroPython
separadamente; consulte
[`firmware/esp32/micropython/README.md`](../firmware/esp32/micropython/README.md).

## Referências

- [Descritor da placa HUSKYLENS SEN0305](../boards/huskylens-sen0305/board.toml)
- [Ferramenta de gravação `hkflash.py`](../tools/hkflash.py)
- [Builds do TechLens no GitHub Actions](https://github.com/mosanielbr-hub/TechLens/actions)
