# Receptor ESP32-S3 e página Corrida

O ESP32-S3 consulta periodicamente o modo CORRIDA da HUSKYLENS pela UART, guarda o resultado mais recente e o disponibiliza na página web. A página mostra X da linha esquerda, X da linha direita, X central, curvatura estimada e os pontos da trajetória.

## Compilar

Com o PlatformIO instalado:

```powershell
pio run -d firmware\esp32
```

No Windows, se a compilação falhar ao localizar `esp32s3.peripherals.ld` por causa do `ú` no caminho do perfil do usuário, use o nome curto ASCII do perfil para o diretório de pacotes do PlatformIO:

```powershell
$env:PLATFORMIO_CORE_DIR = 'C:\Users\USURIO~2\.platformio'
pio run -d 'C:\Users\USURIO~2\Documents\Codex\FIRA-Vision\firmware\esp32'
```

O caminho curto `USURIO~2` vale para este computador; confira o nome curto com `cmd /c dir C:\Users /x` se necessário.

## Página e Wi-Fi

O ESP32-S3 cria uma rede Wi-Fi própria:

- Rede: `FIRA-Vision`
- Senha: `fira-view`
- Página: `http://192.168.4.1/`

Conecte o celular ou PC à rede do ESP32 e abra o endereço acima. A página consulta `/race` a cada 200 ms. Se ainda não houver uma detecção válida, ela mostra que está aguardando a câmera.

## UART entre as placas

Configuração: 115200 baud, 8N1, protocolo binário bidirecional. O ESP32 envia uma consulta `GET_RESULTS` a cada 100 ms; a HUSKYLENS responde com o último resultado publicado pelo CORRIDA.

No conector UART externo da HUSKYLENS, o firmware seleciona UART1 nos pinos K210 IO34 (RX) e IO35 (TX). No ESP32-S3 deste projeto, usa GPIO18 (RX) e GPIO17 (TX):

| HUSKYLENS | ESP32-S3 |
| --- | --- |
| IO35 / UART1 TX | GPIO18 / UART RX |
| IO34 / UART1 RX | GPIO17 / UART TX |
| GND | GND |

Use nível lógico de 3,3 V e una os terras. O ESP32 consulta resultados; ele não recebe imagens. A HUSKYLENS envia X em pixels da imagem 320 × 240, curvatura estimada e amostras do centro da trajetória. Quadros sem uma detecção consistente são respondidos sem itens, e a página permanece em “aguardando”.

Os valores dependem de o CORRIDA conseguir detectar a pista. Se `HKRACEINFO` mostrar `valid=0`, o ESP32 pode estar comunicando normalmente, mas a página não terá coordenadas válidas para exibir.
