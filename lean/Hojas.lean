import Std.Tactic.BVDecide
/-
  «Hojas»: trucos de 64 bits (varios datos en un registro) demostrados para TODAS las entradas y emitidos a C.

  Se demuestra y se imprime la misma expresión, y `BitVec 64` se comporta como `uint64_t` (suma y producto dan la
  vuelta), así que entre el teorema y el C solo queda el impresor.

  `noDigito_ok`   8 bytes a la vez: marca los que no son '0'..'9'. Con `ctz` da la longitud del número sin bucle.
  `ocho_ok`       8 dígitos ASCII → su valor, con 3 productos y sin saltos.
  `primeros_ok`   Las primeras n cifras de 8 bytes, con el mismo cálculo.
  `juntaBits_ok`  8 bytes de comparar → 8 bits.
  `entre255_ok`   4 canales de 16 bits a la vez: x/255 redondeado, exacto y sin dividir (mezcla de colores).

  Lo escribe Emisor.lean en gen/hojas.h (pruebas/hojas.c lo compara con la versión ingenua)
  `bv_decide` pasa el problema a un resolutor SAT y comprueba su certificado con código compilado de Lean: por eso
  `#print axioms` enseña un axioma `…_native…`. Es la única pieza del kit que confía en el compilador de Lean.
-/
namespace Hojas

inductive E where
  | v
  | k (n : BitVec 64)
  | add (a b : E)
  | mul (a b : E)
  | and (a b : E)
  | or (a b : E)
  | xor (a b : E)
  | shr (a : E) (n : Nat)

namespace E
def eval (x : BitVec 64) : E → BitVec 64
  | v => x
  | k n => n
  | add a b => a.eval x + b.eval x
  | mul a b => a.eval x * b.eval x
  | and a b => a.eval x &&& b.eval x
  | or a b => a.eval x ||| b.eval x
  | xor a b => a.eval x ^^^ b.eval x
  | shr a n => a.eval x >>> n

def c : E → String
  | v => "v"
  | k n => s!"UINT64_C(0x{n.toHex})"
  | add a b => s!"({a.c} + {b.c})"
  | mul a b => s!"({a.c} * {b.c})"
  | and a b => s!"({a.c} & {b.c})"
  | or a b => s!"({a.c} | {b.c})"
  | xor a b => s!"({a.c} ^ {b.c})"
  | shr a n => s!"({a.c} >> {n})"

/-- En C, desplazar 64 o más es comportamiento indefinido: no se emite nada que lo haga. -/
def valida : E → Bool
  | v | k _ => true
  | add a b | mul a b | and a b | or a b | xor a b => a.valida && b.valida
  | shr a n => a.valida && decide (n < 64)
end E
open E

/-! ## Qué bytes no son dígitos -/

def noDigito : E :=
  let t := xor v (k 0x3030303030303030#64)
  and (or (add (and t (k 0x7F7F7F7F7F7F7F7F#64)) (k 0x7676767676767676#64)) t) (k 0x8080808080808080#64)

def esDigito (b : BitVec 8) : Bool := 0x30#8 ≤ b && b ≤ 0x39#8

/-- El bit alto de cada byte dice si no es un dígito; los demás bits son 0. -/
theorem noDigito_ok (x : BitVec 64) :
    (noDigito.eval x).extractLsb' 0 8 = (if esDigito (x.extractLsb' 0 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 8 8 = (if esDigito (x.extractLsb' 8 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 16 8 = (if esDigito (x.extractLsb' 16 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 24 8 = (if esDigito (x.extractLsb' 24 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 32 8 = (if esDigito (x.extractLsb' 32 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 40 8 = (if esDigito (x.extractLsb' 40 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 48 8 = (if esDigito (x.extractLsb' 48 8) then 0#8 else 0x80#8) ∧
    (noDigito.eval x).extractLsb' 56 8 = (if esDigito (x.extractLsb' 56 8) then 0#8 else 0x80#8) := by
  simp only [noDigito, eval, esDigito]
  refine ⟨?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_⟩ <;> bv_decide

/-! ## Ocho dígitos (el primero, en el byte bajo: carga normal en ARM y x86) -/

def ocho : E :=
  let a := shr (mul (and v (k 0x0F0F0F0F0F0F0F0F#64)) (k 2561#64)) 8
  let b := shr (mul (and a (k 0x00FF00FF00FF00FF#64)) (k 6553601#64)) 16
  shr (mul (and b (k 0x0000FFFF0000FFFF#64)) (k 42949672960001#64)) 32

/-- El dígito `i`-ésimo, como número. -/
def dig (x : BitVec 64) (i : Nat) : BitVec 64 := (x >>> (8 * i)) &&& 0x0F#64

theorem etapa1 (x : BitVec 64) :
    ((x &&& 0x0F0F0F0F0F0F0F0F#64) * 2561#64) >>> 8 &&& 0x00FF00FF00FF00FF#64 =
      (10#64 * dig x 0 + dig x 1) + (10#64 * dig x 2 + dig x 3) <<< 16
      + (10#64 * dig x 4 + dig x 5) <<< 32 + (10#64 * dig x 6 + dig x 7) <<< 48 := by
  unfold dig; bv_decide

theorem etapa2 (p q r s : BitVec 64) (hp : p ≤ 165#64) (hq : q ≤ 165#64) (hr : r ≤ 165#64) (hs : s ≤ 165#64) :
    ((p + q <<< 16 + r <<< 32 + s <<< 48) * 6553601#64) >>> 16 &&& 0x0000FFFF0000FFFF#64 =
      (100#64 * p + q) + (100#64 * r + s) <<< 32 := by
  bv_decide

theorem etapa3 (p q : BitVec 64) (hp : p ≤ 65535#64) (hq : q ≤ 65535#64) :
    ((p + q <<< 32) * 42949672960001#64) >>> 32 = 10000#64 * p + q := by
  -- De una vez, el SAT se atasca. El producto por 10000·2³² + 1 es una suma con un desplazamiento (álgebra):
  have k (y : BitVec 64) : y <<< 32 = y * 4294967296#64 := by bv_decide
  have h1 : (p + q <<< 32) * 42949672960001#64 = p + q <<< 32 + (10000#64 * p) <<< 32 := by
    rw [k, k]; grind
  have h2 : 10000#64 * p ≤ 655350000#64 := by bv_decide
  rw [h1]
  generalize 10000#64 * p = w at *
  bv_decide

theorem par_cabe (x : BitVec 64) (i j : Nat) : 10#64 * dig x i + dig x j ≤ 165#64 := by
  unfold dig; generalize x >>> (8 * i) = a; generalize x >>> (8 * j) = b; bv_decide

theorem cuatro_cabe (p q : BitVec 64) (hp : p ≤ 165#64) (hq : q ≤ 165#64) : 100#64 * p + q ≤ 65535#64 := by
  bv_decide

theorem ocho_ok (x : BitVec 64) :
    ocho.eval x = 10000000#64 * dig x 0 + 1000000#64 * dig x 1 + 100000#64 * dig x 2 + 10000#64 * dig x 3
      + 1000#64 * dig x 4 + 100#64 * dig x 5 + 10#64 * dig x 6 + dig x 7 := by
  simp only [ocho, eval]
  rw [etapa1, etapa2 _ _ _ _ (par_cabe x 0 1) (par_cabe x 2 3) (par_cabe x 4 5) (par_cabe x 6 7),
    etapa3 _ _ (cuatro_cabe _ _ (par_cabe x 0 1) (par_cabe x 2 3)) (cuatro_cabe _ _ (par_cabe x 4 5) (par_cabe x 6 7))]
  grind

/-! ## Las primeras `n` cifras: correrlas al final deja ceros delante, que no cambian el valor -/

def valor (x : BitVec 64) : Nat → BitVec 64
  | 0 => 0#64
  | n + 1 => 10#64 * valor x n + dig x n

/-- Lo que hace `numero_justo` en motor/orden.c: `x << (56 - 8 n) << 8`, en dos veces porque con `n = 0` son 64. -/
theorem primeros_ok (x : BitVec 64) (n : Nat) (h : n ≤ 7) :
    ocho.eval (x <<< (56 - 8 * n) <<< 8) = valor x n := by
  rw [ocho_ok]
  -- Cada cifra de la palabra corrida es un 0 o una de `x`: eso lo ve el SAT. Los productos, por álgebra.
  have cero (i : Nat) (hi : i < 8 - n) : dig (x <<< (56 - 8 * n) <<< 8) i = 0#64 := by
    have c : n = 0 ∨ n = 1 ∨ n = 2 ∨ n = 3 ∨ n = 4 ∨ n = 5 ∨ n = 6 ∨ n = 7 := by omega
    have d : i = 0 ∨ i = 1 ∨ i = 2 ∨ i = 3 ∨ i = 4 ∨ i = 5 ∨ i = 6 ∨ i = 7 := by omega
    rcases c with h | h | h | h | h | h | h | h <;> subst h <;>
      rcases d with h | h | h | h | h | h | h | h <;> subst h <;> first | omega | (clear hi; simp only [dig]; bv_decide)
  have cifra (j : Nat) (hj : j < n) : dig (x <<< (56 - 8 * n) <<< 8) (8 - n + j) = dig x j := by
    have c : n = 0 ∨ n = 1 ∨ n = 2 ∨ n = 3 ∨ n = 4 ∨ n = 5 ∨ n = 6 ∨ n = 7 := by omega
    have d : j = 0 ∨ j = 1 ∨ j = 2 ∨ j = 3 ∨ j = 4 ∨ j = 5 ∨ j = 6 ∨ j = 7 := by omega
    rcases c with h | h | h | h | h | h | h | h <;> subst h <;>
      rcases d with h | h | h | h | h | h | h | h <;> subst h <;> first | omega | (clear cero hj; simp only [dig]; bv_decide)
  have c : n = 0 ∨ n = 1 ∨ n = 2 ∨ n = 3 ∨ n = 4 ∨ n = 5 ∨ n = 6 ∨ n = 7 := by omega
  generalize x <<< (56 - 8 * n) <<< 8 = y at *
  rcases c with h | h | h | h | h | h | h | h <;> subst h
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), cero 3 (by omega), cero 4 (by omega), cero 5 (by omega), cero 6 (by omega), cero 7 (by omega)]; simp [valor]
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), cero 3 (by omega), cero 4 (by omega), cero 5 (by omega), cero 6 (by omega), show dig y 7 = dig x 0 from cifra 0 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), cero 3 (by omega), cero 4 (by omega), cero 5 (by omega), show dig y 6 = dig x 0 from cifra 0 (by omega), show dig y 7 = dig x 1 from cifra 1 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), cero 3 (by omega), cero 4 (by omega), show dig y 5 = dig x 0 from cifra 0 (by omega), show dig y 6 = dig x 1 from cifra 1 (by omega), show dig y 7 = dig x 2 from cifra 2 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), cero 3 (by omega), show dig y 4 = dig x 0 from cifra 0 (by omega), show dig y 5 = dig x 1 from cifra 1 (by omega), show dig y 6 = dig x 2 from cifra 2 (by omega), show dig y 7 = dig x 3 from cifra 3 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), cero 1 (by omega), cero 2 (by omega), show dig y 3 = dig x 0 from cifra 0 (by omega), show dig y 4 = dig x 1 from cifra 1 (by omega), show dig y 5 = dig x 2 from cifra 2 (by omega), show dig y 6 = dig x 3 from cifra 3 (by omega), show dig y 7 = dig x 4 from cifra 4 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), cero 1 (by omega), show dig y 2 = dig x 0 from cifra 0 (by omega), show dig y 3 = dig x 1 from cifra 1 (by omega), show dig y 4 = dig x 2 from cifra 2 (by omega), show dig y 5 = dig x 3 from cifra 3 (by omega), show dig y 6 = dig x 4 from cifra 4 (by omega), show dig y 7 = dig x 5 from cifra 5 (by omega)]; simp only [valor]; grind
  · rw [cero 0 (by omega), show dig y 1 = dig x 0 from cifra 0 (by omega), show dig y 2 = dig x 1 from cifra 1 (by omega), show dig y 3 = dig x 2 from cifra 2 (by omega), show dig y 4 = dig x 3 from cifra 3 (by omega), show dig y 5 = dig x 4 from cifra 4 (by omega), show dig y 6 = dig x 5 from cifra 5 (by omega), show dig y 7 = dig x 6 from cifra 6 (by omega)]; simp only [valor]; grind

/-! ## Un bit de cada byte, juntos: el movemask que ARM no tiene -/

def juntaBits : E := shr (mul (and v (k 0x8040201008040201#64)) (k 0x0101010101010101#64)) 56

/-- El bit `i` sale del byte `i`. Con bytes que son 0 o 255, como los de una comparación, es la máscara. -/
theorem juntaBits_ok (x : BitVec 64) :
    juntaBits.eval x = (x &&& 1#64) ||| (x >>> 8 &&& 2#64) ||| (x >>> 16 &&& 4#64) ||| (x >>> 24 &&& 8#64)
      ||| (x >>> 32 &&& 16#64) ||| (x >>> 40 &&& 32#64) ||| (x >>> 48 &&& 64#64) ||| (x >>> 56 &&& 128#64) := by
  simp only [juntaBits, eval]
  have h (y : BitVec 64) : y * 0x0101010101010101#64 = y + y <<< 8 + y <<< 16 + y <<< 24 + y <<< 32 + y <<< 40 + y <<< 48 + y <<< 56 := by
    have k1 : y <<< 8 = y * 0x100#64 := by bv_decide
    have k2 : y <<< 16 = y * 0x10000#64 := by bv_decide
    have k3 : y <<< 24 = y * 0x1000000#64 := by bv_decide
    have k4 : y <<< 32 = y * 0x100000000#64 := by bv_decide
    have k5 : y <<< 40 = y * 0x10000000000#64 := by bv_decide
    have k6 : y <<< 48 = y * 0x1000000000000#64 := by bv_decide
    have k7 : y <<< 56 = y * 0x100000000000000#64 := by bv_decide
    rw [k1, k2, k3, k4, k5, k6, k7]; grind
  rw [h]; bv_decide

/-! ## x / 255 redondeado, cuatro canales a la vez -/

def entre255 : E :=
  let t := add v (k 0x0080008000800080#64)
  and (shr (add t (and (shr t 8) (k 0x00FF00FF00FF00FF#64))) 8) (k 0x00FF00FF00FF00FF#64)

/-- El teorema de un canal, con números normales y corrientes. -/
theorem entre255_un_canal (n : Nat) (h : n ≤ 255 * 255) :
    (n + 128 + (n + 128) / 256) / 256 = (n + 127) / 255 := by omega

def canal (x : BitVec 64) (i : Nat) : BitVec 16 := x.extractLsb' (16 * i) 16

theorem entre255_ok (x : BitVec 64) (h0 : canal x 0 ≤ 65025#16) (h1 : canal x 1 ≤ 65025#16)
    (h2 : canal x 2 ≤ 65025#16) (h3 : canal x 3 ≤ 65025#16) :
    canal (entre255.eval x) 0 = (canal x 0 + 127#16) / 255#16 ∧
    canal (entre255.eval x) 1 = (canal x 1 + 127#16) / 255#16 ∧
    canal (entre255.eval x) 2 = (canal x 2 + 127#16) / 255#16 ∧
    canal (entre255.eval x) 3 = (canal x 3 + 127#16) / 255#16 := by
  simp only [entre255, eval, canal] at *
  refine ⟨?_, ?_, ?_, ?_⟩ <;> bv_decide

/-! ## Emisión -/

theorem todas_validas : noDigito.valida = true ∧ ocho.valida = true ∧ juntaBits.valida = true ∧ entre255.valida = true := by decide

def funcion (nombre doc : String) (e : E) : String :=
  s!"/* {doc} */\nstatic inline uint64_t {nombre}(uint64_t v) \{\n    return {e.c};\n}\n\n"

def texto : String :=
    "/* GENERADO por lean/Emisor.lean a partir de Hojas: no tocar. */\n#pragma once\n#include <stdint.h>\n\n"
    ++ Hojas.funcion "no_digito" "Bit alto de cada byte que no es '0'..'9' (Hojas.noDigito_ok)." Hojas.noDigito
    ++ Hojas.funcion "ocho_digitos" "Valor de 8 digitos ASCII; el primero, en el byte bajo (Hojas.ocho_ok)." Hojas.ocho
    ++ Hojas.funcion "junta_bits" "El bit i del byte i, juntos en el byte bajo (Hojas.juntaBits_ok)." Hojas.juntaBits
    ++ Hojas.funcion "entre255x4" "x/255 redondeado en 4 canales de 16 bits, cada uno <= 65025 (Hojas.entre255_ok)." Hojas.entre255

end Hojas

#print axioms Hojas.noDigito_ok
#print axioms Hojas.ocho_ok
#print axioms Hojas.primeros_ok
#print axioms Hojas.juntaBits_ok
#print axioms Hojas.entre255_un_canal
#print axioms Hojas.entre255_ok
