# Cardputer Classicals.de — Classical Music Streamer & Offline Player

Firmware open-source para o **M5Stack Cardputer-Adv** (ESP32-S3 + codec ES8311 + saída P2 3.5 mm) que permite explorar, buscar, ouvir via **streaming Wi-Fi** e **salvar no microSD (modo offline)** o acervo de música clássica do [Classicals.de](https://www.classicals.de/).

---

## Recursos

- **Streaming HTTPS direto** dos servidores do Classicals.de (sem necessidade de servidor intermediário).
- **Modo Offline (microSD):** pressione `D` durante a reprodução para salvar a faixa atual em `/classicals/` no microSD e ouça sem internet na aba **Offline (SD)**.
- **Áudio ES8311 (Cardputer-Adv):** alto-falante interno de 1 W com comutação automática para fones de ouvido na saída **P2 (3.5 mm)**.
- **Busca pelo teclado físico:** navegue por compositores (com atalho `A–Z`) ou busque por compositor, obra ou movimento.
- **Setup fácil (inclusive via iOS / Android):**
  - Configure o Wi-Fi diretamente no aparelho (Menu → `5. Wi-Fi Setup`) **ou** coloque um arquivo simples `wifi.txt` na raiz do microSD.
  - Sincronize o catálogo diretamente pelo Wi-Fi (Menu → `6. Sync Catalog`) ou copie `catalog/catalog.tsv` para a raiz do microSD.
- **Compatível com M5Launcher** (`.bin` pronto em `dist/`) e **flash direto via USB-C** (`pio run -t upload`).

---

## Instalação Rápida (Sem PC — iOS / Android + M5Launcher)

1. Baixe dois arquivos deste repositório (ou da aba **Releases**):
   - `dist/Cardputer-ClassicalsDE.bin` (apenas o app Classicals.de)
   - `catalog/catalog.tsv`
2. Copie `catalog.tsv` para a **raiz do cartão microSD** (`/catalog.tsv`).
3. Envie `Cardputer-ClassicalsDE.bin` para o Cardputer-Adv via **M5Launcher WebUI** (pelo navegador do iPhone/Android) ou copie para `/apps/` no microSD e inicie pelo M5Launcher.
4. No primeiro uso, vá em **5. Wi-Fi Setup** para conectar à sua rede 2.4 GHz (ou crie um arquivo `/wifi.txt` no microSD com o SSID na linha 1 e a senha na linha 2).

> **Dica:** O firmware já inclui um catálogo embutido de amostra para funcionar mesmo sem cartão microSD.

---

## Compilação e Flash Direto (PlatformIO / USB-C)

```bash
# Compilar firmware e gerar .bin em dist/
pio run

# Enviar diretamente para o Cardputer-Adv via USB-C
pio run -t upload

# Abrir monitor serial
pio device monitor
```

Após compilar, dois binários são gerados automaticamente em `dist/`:
- `dist/Cardputer-ClassicalsDE.bin` — apenas o aplicativo **Classicals.de** (pronto para carregar pelo M5Launcher via microSD/WebUI)
- `dist/Cardputer-ClassicalsDE-Standalone.bin` — imagem completa (bootloader + partições + app) para quem quiser gravar direto sem launcher com `esptool` / web flashers

---

## Atualizando o Catálogo (`catalog.json` e `catalog.tsv`)

```bash
python3 tools/scrape_catalog.py --out-dir catalog
```

O script não requer dependências externas (usa apenas biblioteca padrão do Python 3) e gera:
- `catalog/catalog.json` — catálogo estruturado em JSON
- `catalog/catalog.tsv` — formato compacto otimizado para baixo consumo de RAM no ESP32-S3 (sem PSRAM)

---

## Controles do Teclado

| Tela | Teclas | Ação |
| :--- | :--- | :--- |
| **Listas** | `;` / `.` | Subir / Descer |
| **Compositores** | `A`–`Z` | Pular para letra inicial |
| **Geral** | `Enter` | Selecionar / Abrir |
| **Geral** | `` ` `` (ESC) ou `Del` | Voltar |
| **Now Playing** | `Espaço` ou `Enter` | Play / Pause |
| **Now Playing** | `,` / `/` (ou `P` / `N`) | Faixa Anterior / Próxima |
| **Now Playing** | `+` / `-` (ou `;` / `.`) | Aumentar / Diminuir Volume |
| **Now Playing** | `D` | Salvar faixa atual no microSD (Offline) |
| **Now Playing** | `S` | Alternar Shuffle |
| **Now Playing** | `X` | Parar reprodução |

---

## Créditos e Licença

- **Gravações de áudio:** Todas as gravações pertencem ao [Classicals.de](https://www.classicals.de/) (Gregor Quendel) e são disponibilizadas sob a licença **Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0)**, salvo indicação contrária na página da obra. Apoie o projeto original em [classicals.de](https://www.classicals.de/).
- **Código do firmware:** Licença MIT.
