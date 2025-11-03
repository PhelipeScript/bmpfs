# BMPFS - BMP Steganography Filesystem

Sistema de arquivos FUSE que armazena dados dentro de imagens BMP usando esteganografia LSB (Least Significant Bit), compressão zlib e criptografia libsodium.

## Características

- **Esteganografia LSB**: Arquivos são escondidos nos 2 bits menos significativos de cada byte de pixel
- **Criptografia**: Todos os dados são criptografados usando libsodium 
- **Compressão**: Dados são comprimidos com zlib antes de serem armazenados
- **Gestão de espaço**: Reutilização inteligente de gaps na imagem
- **Operações FUSE**: create, read, write, unlink, readdir

## Pré-requisitos

```bash
# Arch Linux
sudo pacman -S fuse3 libsodium zlib gcc make

# Ubuntu/Debian
sudo apt-get install libfuse3-dev libsodium-dev zlib1g-dev gcc make

# Fedora/RHEL
sudo dnf install fuse3-devel libsodium-devel zlib-devel gcc make
```

## Compilação

```bash
make
```

Isso irá compilar o executável `bmpfs` no diretório `build/`.

## Criando uma Imagem BMP de Teste
Uma imagem BMP de exemplo está disponível em `assets/image.bmp` para você testar.

ou se quiser criar uma outra para teste:

```bash
# Criar imagem BMP 800x600 (aproximadamente 1.4 MB)
convert -size 800x600 xc:white test.bmp

# Ou usar Python com PIL
python3 << EOF
from PIL import Image
img = Image.new('RGB', (800, 600), color='white')
img.save('test.bmp')
EOF
```

## Uso

### 1. Montar o Filesystem

```bash
# Criar ponto de montagem
mkdir ~/bmp_mount

# Montar (será solicitada a senha)
./bmpfs assets/image.bmp ~/bmp_mount
```

Você será solicitado a inserir uma senha para criptografia. **Guarde esta senha**, pois você precisará dela sempre que montar o filesystem.

### 2. Usar como Filesystem Normal

```bash
# Criar arquivo
echo "Dados secretos!" > ~/bmp_mount/secreto.txt

# Listar arquivos
ls -lh ~/bmp_mount/

# Ler arquivo
cat ~/bmp_mount/secreto.txt

# Copiar arquivo para dentro
cp blah.c ~/bmp_mount/

# Remover arquivo
rm ~/bmp_mount/secreto.txt
```

### 3. Desmontar

```bash
# Desmontar
fusermount3 -u ~/bmp_mount

# Ou com sudo se necessário
sudo umount ~/bmp_mount
```

### 4. Remontar em Outro Lugar

```bash
# A imagem BMP agora contém seus dados!
# Pode copiá-la, enviá-la, etc.
cp assets/image.bmp imagem_com_dados.bmp

# Montar novamente (use a mesma senha!)
./bmpfs imagem_com_dados.bmp ~/outro_local/
```

## Estrutura do Projeto

```
.
├── headers/
│   ├── globals.h       # Definições globais e estruturas
│   ├── bmp_utils.h     # Utilitários para BMP
│   ├── stego.h         # Funções de esteganografia
│   ├── compress.h      # Compressão/descompressão
│   ├── crypto.h        # Criptografia
│   └── fs.h            # Gerenciamento do filesystem
├── src/
│   ├── main.c          # Ponto de entrada e operações FUSE
│   ├── bmp_utils.c     # Leitura de headers BMP
│   ├── stego.c         # Implementação LSB
│   ├── compress.c      # Wrapper para zlib
│   ├── crypto.c        # Wrapper para libsodium
│   └── fs.c            # Persistência e alocação
├── assets/
│   └── image.bmp       # Imagem de exemplo para testes
├── Makefile
└── README.md
```

## Como Funciona a Esteganografia

### Técnica LSB (Least Significant Bit)

1. **Pixels da imagem BMP**: Cada pixel tem 3 bytes (RGB), cada byte tem 8 bits
2. **Modificação imperceptível**: Alteramos apenas os 2 bits menos significativos
3. **Capacidade**: Para imagem 800x600 RGB:
   - Total de bytes de pixel: 800 × 600 × 3 = 1,440,000 bytes
   - Bits disponíveis (2 por byte): 2,880,000 bits
   - Capacidade de armazenamento: ~352 KB de dados

### Fluxo de Escrita

```
Dados Originais
    ↓
[Compressão ZLIB]
    ↓
Dados Comprimidos
    ↓
[Criptografia AES-256 + Salt + Nonce]
    ↓
Dados Criptografados
    ↓
[Esteganografia LSB]
    ↓
Pixels da Imagem BMP (modificados)
```

### Fluxo de Leitura

```
Pixels da Imagem BMP
    ↓
[Extração LSB]
    ↓
Dados Criptografados
    ↓
[Descriptografia com Senha]
    ↓
Dados Comprimidos
    ↓
[Descompressão ZLIB]
    ↓
Dados Originais
```

## Segurança

- **Senha forte**: Use senhas complexas (min. 12 caracteres)
- **Argon2id**: Derivação de chave resistente a ataques de força bruta
- **Salt único**: Cada arquivo tem seu próprio salt aleatório
- **Nonce único**: Cada criptografia usa nonce aleatório
- **AES-256**: Criptografia forte via libsodium

## Limitações

- Apenas imagens BMP são suportadas
- Máximo de 100 arquivos simultâneos
- A senha deve ser a mesma em todas as montagens
- Modificar a imagem BMP externamente corromperá o filesystem
- A capacidade depende do tamanho da imagem

## Troubleshooting

### Erro ao montar

```bash
# Verificar se FUSE está disponível
lsmod | grep fuse

# Carregar módulo se necessário
sudo modprobe fuse

# Verificar permissões
ls -l /dev/fuse
```

### "Senha incorreta" ao montar

A senha deve ser exatamente a mesma usada ao criar os arquivos. Senhas são case-sensitive.

### Imagem corrompida

Se a imagem BMP foi modificada por outro programa (editor de imagens), os dados podem ser perdidos. Sempre mantenha backup da imagem BMP.

### Espaço insuficiente

Calcule a capacidade: `(largura × altura × 3 × 2) / 8` bytes disponíveis.
Após compressão e criptografia, pode armazenar menos que isso.

## Exemplo de Capacidade

Para uma imagem BMP de 1920x1080 com 24 bits por pixel:

```
Tamanho da área de pixels: 1920 × 1080 × 3 = 6.220.800 bytes
Capacidade teórica: 6.220.800 × 2 / 8 = 1.555.200 bytes (~1.5 MB)
Capacidade real: ~1.5 MB (considerando compressão)
```

## Avisos Legais

⚠️ **Este software é fornecido para fins educacionais**

- Use apenas com suas próprias imagens e dados
- Não use para ocultar informações ilegais
- Mantenha backups dos seus dados importantes
- Esteganografia não é inviolável

## Contribuindo

Melhorias possíveis:
- Suporte a outros formatos de imagem
- Interface gráfica
- Múltiplas senhas por arquivo
- Fragmentação de arquivos grandes
- Compressão adaptativa

## Licença

Código de exemplo educacional - use por sua conta e risco.

## Referências

- [FUSE (Filesystem in Userspace)](https://github.com/libfuse/libfuse)
- [zlib](https://zlib.net/)
- [libsodium](https://libsodium.gitbook.io/)
- [Steganography LSB](https://en.wikipedia.org/wiki/Steganography)

---

**Nota**: A imagem em `assets/image.bmp` é fornecida apenas para testes. Use suas próprias imagens para dados reais.

---

<p align="center"><b>Desenvolvido com</b>: FUSE3 + zlib + libsodium + LSB Steganography</p>
