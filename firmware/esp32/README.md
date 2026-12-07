# Receptor ESP32-S3 TechLens e página Corrida

O ESP32-S3 recebe continuamente pela UART os resultados do modo CORRIDA da HUSKYLENS, guarda o quadro mais recente e o disponibiliza na página web. A página mostra as duas bordas, a linha tracejada, a trajetória central, curvatura e diagnóstico da UART. Os dados parciais são preservados mesmo quando o detector não vê as três linhas.

## Compilar

Com o PlatformIO instalado:

```powershell
pio run -d firmware\esp32
```

No Windows, se o usuário do Windows tiver caracteres acentuados no caminho, use uma unidade temporária ASCII para o projeto e o nome curto para a pasta do PlatformIO:

```powershell
$env:PLATFORMIO_CORE_DIR = 'C:\Users\USURIO~2\.platformio'
subst Z: 'C:\Users\Usuário\Documents\Codex'
pio run -d 'Z:\TechLens\firmware\esp32'
subst Z: /D
```

O caminho curto `USURIO~2` vale para este computador; confira o nome curto com `cmd /c dir C:\Users /x` se necessário. A unidade `Z:` deve estar livre; escolha outra letra se estiver em uso.

## Página e Wi-Fi

O ESP32-S3 cria uma rede Wi-Fi própria:

- Rede: `TechLens` (a senha permanece `fira-view`)
- Senha: `fira-view`
- Página: `http://192.168.4.1/`

Conecte o celular ou PC à rede do ESP32 e abra o endereço acima. A página consulta `/race` a cada 200 ms. O diagnóstico mostra quadros recebidos, quadros inválidos, bytes recebidos e idade do último quadro. Assim é possível distinguir falha UART de pista ainda não detectada.

## UART entre as placas

Configuração: 115200 baud, 8N1, protocolo binário unidirecional. A HUSKYLENS envia o quadro mais recente após cada captura do modo CORRIDA, sem depender de consultas do ESP32. Os itens são: ID 1 borda esquerda, ID 2 borda direita, ID 3 tracejada central, ID 4 trajetória central (o campo `flags` indica o estado da pista e `reserved` contém curvatura), IDs 5–8 amostras da trajetória. Quadros parciais e quadros sem linhas também são enviados.

No conector UART externo da HUSKYLENS, o firmware seleciona UART1 nos pinos K210 IO34 (RX) e IO35 (TX). Para este enlace unidirecional, ligue somente o TX da câmera ao RX do ESP32-S3:

| HUSKYLENS | ESP32-S3 |
| --- | --- |
| IO35 / UART1 TX | GPIO18 / UART RX |
| GND | GND |

Use nível lógico de 3,3 V e GND comum. IO34 e GPIO17 ficam desconectados. O ESP32 recebe coordenadas em pixels da imagem 320 × 240, curvatura estimada e amostras do centro da trajetória; ele não recebe imagens.

Estados do modo CORRIDA: `1` = três linhas; `2` = borda esquerda + tracejada (corrigir para a direita); `3` = tracejada + borda direita (corrigir para a esquerda); `4` = duas bordas, tracejada ausente; `5/6` = somente borda esquerda/direita. Para diagnóstico local da HUSKYLENS, use `HKRACEINFO`; para o enlace, confira os contadores da página. Se `RX` ficar em zero, verifique IO35→GPIO18 e GND. Se `RX` aumentar mas `quadros` não, os dados chegaram, mas enquadramento, baud ou firmware não coincidem.
