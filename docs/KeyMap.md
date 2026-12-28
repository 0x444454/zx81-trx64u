# ZX81 to C64 keyboard mapping

This table describes the ZX80/ZX81 to C64 keyboard mapping.  
The mappings are physical key translations; the resulting character or BASIC keyword depends on the ZX81 cursor mode.  
The original machine has BASIC keywords printed on each key. The FPGA can't magically print on keys (yet ;-), so also use this image as reference:

![zx81 keyboard](../media/ZX81_keyboard.svg)
_The original ZX81 keyboard, UK version (use it for reference)._  


**IMPORTANT:** **``C=``** means the Commodore key, and it acts as the ZX81's **``SHIFT``** key.  
This may seem a weird choice, but I think the C64's SHIFT key is more naturally used to select symbols as seen on the C64 keyboard.  
So, ``SHIFT + 9`` will type a right-parenthesis (as expected on a C64 keyboard), while ``C= + 9`` will enter GRAPHICS mode as on the original machine (the "G" cursor).  
You can still use ``C=`` for native shifted combos. For example, ``C= + O`` will also generate a right-parenthesis.  
Some ZX Graphics symbols are not present in PETSCII, so no remapping has been done and you'll have to check the reference picture above.  

## Generic mapping

| ZX81 key/action | C64 keys | Notes |
|---|---|---|
| A–Z | A–Z | Letters map by position/name; C64 SHIFT + letter still sends the unshifted ZX81 letter. |
| 0–9 | 0–9 | Use C= with a digit for the ZX81 SHIFT function. |
| SPACE | SPACE | |
| NEWLINE | RETURN | |
| SHIFT | C= | Hold C= with another key for native ZX81 shifted functions. |
| BREAK | RUN/STOP | Sends ZX81 SHIFT + SPACE. |
| RUBOUT | INST/DEL | Sends ZX81 SHIFT + 0. |
| Cursor left | SHIFT + CRSR left/right | Sends ZX81 SHIFT + 5. |
| Cursor down | CRSR up/down | Sends ZX81 SHIFT + 6. |
| Cursor up | SHIFT + CRSR up/down | Sends ZX81 SHIFT + 7. |
| Cursor right | CRSR left/right | Sends ZX81 SHIFT + 8. |
| GRAPHICS | C= + 9 | Toggle graphics mode; press again to leave it. |
| EDIT | C= + 1 | Native ZX81 SHIFT + 1. |
| _FUNCTION_ | C= + RETURN | Native ZX81 SHIFT + NEWLINE. |


## BASIC keywords

**C=** means the Commodore key, which acts as ZX81 SHIFT in this core.  

- **Single key:** Press it when the ZX81 shows the **K** cursor.  This selectes the white keyboard at the **top** of a key.  
- **C= + key:** Hold C= while pressing the key.  
- **_FUNCTION_, then key:** Press **``C= + RETURN``**, release both keys, then press the indicated key. _FUNCTION_ mode lasts for one keypress, and it is used to select the white keyword at the **bottom** of a key.  

| ZX81 BASIC keyword or function | C64 keys |
|---|---|
| `ABS` | _FUNCTION_, then **G** |
| `ACS` | _FUNCTION_, then **S** |
| `AND` | **C= + 2** |
| `ASN` | _FUNCTION_, then **A** |
| `AT` | _FUNCTION_, then **C** |
| `ATN` | _FUNCTION_, then **D** |
| `CHR$` | _FUNCTION_, then **U** |
| `CLEAR` | **X** |
| `CLS` | **V** |
| `CODE` | _FUNCTION_, then **I** |
| `CONT` | **C** |
| `COPY` | **Z** |
| `COS` | _FUNCTION_, then **W** |
| `DIM` | **D** |
| `EXP` | _FUNCTION_, then **X** |
| `FAST` | **C= + F** |
| `FOR` | **F** |
| `GOSUB` | **H** |
| `GOTO` | **G** |
| `IF` | **U** |
| `INKEY$` | _FUNCTION_, then **B** |
| `INPUT` | **I** |
| `INT` | _FUNCTION_, then **R** |
| `LEN` | _FUNCTION_, then **K** |
| `LET` | **L** |
| `LIST` | **K** |
| `LLIST` | **C= + G** |
| `LN` | _FUNCTION_, then **Z** |
| `LOAD` | **J** |
| `LPRINT` | **C= + S** |
| `NEW` | **A** |
| `NEXT` | **N** |
| `NOT` | _FUNCTION_, then **N** |
| `OR` | **C= + W** |
| `PAUSE` | **M** |
| `PEEK` | _FUNCTION_, then **O** |
| `PI` / `π` | _FUNCTION_, then **M** |
| `PLOT` | **Q** |
| `POKE` | **O** |
| `PRINT` | **P** |
| `RAND` | **T** |
| `REM` | **E** |
| `RETURN` | **Y** |
| `RND` | _FUNCTION_, then **T** |
| `RUN` | **R** |
| `SAVE` | **S** |
| `SCROLL` | **B** |
| `SGN` | _FUNCTION_, then **F** |
| `SIN` | _FUNCTION_, then **Q** |
| `SLOW` | **C= + D** |
| `SQR` | _FUNCTION_, then **H** |
| `STEP` | **C= + E** |
| `STOP` | **C= + A** |
| `STR$` | _FUNCTION_, then **Y** |
| `TAB` | _FUNCTION_, then **P** |
| `TAN` | _FUNCTION_, then **E** |
| `THEN` | **C= + 3** |
| `TO` | **C= + 4** |
| `UNPLOT` | **W** |
| `USR` | _FUNCTION_, then **L** |
| `VAL` | _FUNCTION_, then **J** |

Example: to enter `PRINT` at a **K** cursor, press **P**. To enter `SIN`, press and release **C= + RETURN**, then press **Q**.  

## Symbols

**NOTE:** Whether those combos insert a symbol depends on the ZX81's current keyboard mode.  
**NOTE:** The core **ignores unsupported C64 symbols** such as `!`, `#`, `@`.  

| Desired ZX81 symbol | C64 keys | ZX81 keys sent |
|---|---|---|
| `"` | SHIFT + 2 | SHIFT + P |
| `$` | SHIFT + 4 | SHIFT + U |
| `(` | SHIFT + 8 | SHIFT + I |
| `)` | SHIFT + 9 | SHIFT + O |
| `+` | + | SHIFT + K |
| `-` | - | SHIFT + J |
| `*` | * | SHIFT + B |
| `=` | = | SHIFT + L |
| `/` | / | SHIFT + V |
| `;` | ; | SHIFT + X |
| `:` | : | SHIFT + Z |
| `,` | , | SHIFT + `.` |
| `.` | . | . |
| `£` | £ | SHIFT + SPACE |
| `<` | SHIFT + , | SHIFT + N |
| `>` | SHIFT + . | SHIFT + M |
| `?` | SHIFT + / | SHIFT + C |


## Core shortcuts

| C64 key | Action |
|---|---|
| F7 | Toggle the Quicksilva Character Board setting. |

