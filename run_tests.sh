#!/bin/bash
# Testy prekladace IFJ26 -> IFJcode26 (zakladni zadani; rozsireni jsou oddelena).
#
# Pouziti:
#   COMPILER=./compiler IC=./ic26int ./run_tests.sh
#
# Znacky v nazvu testu:
#   (bez prefixu)  test zakladniho zadani - musi projit
#   KNOWN_...      zname selhani (neco jeste neni implementovano); az zacne
#                  fungovat, skript to ohlasi a test staci prejmenovat
#   EXT_...        test rozsireni (FUNEXP, BOOLTHEN ...) - pocita se zvlast
#
# Ocekavane vystupy vychazeji ze specifikace IFJ26/IFJcode26, ne z vystupu prekladace.
# Programy zakladniho zadani nepouzivaji volani funkci uvnitr vyrazu ani vyrazy
# v argumentech (to je rozsireni FUNEXP) a pravdivostni hodnotu nikam neukladaji.

COMPILER=${COMPILER:-./compiler}
IC=${IC:-./ic26int}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
pass=0; fail=0; known=0; fixed=0; ext_ok=0; ext_fail=0

record() { # NAZEV OK(1/0) ZPRAVA
    local name="$1" ok="$2" msg="$3" status
    if [[ "$name" == KNOWN* ]]; then
        if [ "$ok" == 1 ]; then status="OK  <-- uz funguje, prejmenuj test"; fixed=$((fixed+1));
        else status="known ($msg)"; known=$((known+1)); fi
    elif [[ "$name" == EXT* ]]; then
        if [ "$ok" == 1 ]; then status="OK"; ext_ok=$((ext_ok+1));
        else status="FAIL ($msg)"; ext_fail=$((ext_fail+1)); fi
    else
        if [ "$ok" == 1 ]; then status="OK"; pass=$((pass+1));
        else status="FAIL ($msg)"; fail=$((fail+1)); fi
    fi
    printf '%-42s %s\n' "$name" "$status"
}

short() { head -c "$2" "$1" | tr '\n' '~' | tr '\r' '^' | tr '\0' '0'; }

# run_case NAZEV VSTUP OCEKAVANY_VYSTUP OCEKAVANY_RC   (program je v $TMP/p.ifj26)
run_case() {
    local name="$1" input="$2" expected="$3" exp_rc="${4:-0}" crc rc
    timeout 10 $COMPILER < "$TMP/p.ifj26" > "$TMP/p.code" 2> "$TMP/err"; crc=$?
    if [ $crc -ne 0 ]; then
        record "$name" 0 "preklad skoncil s kodem $crc: $(short "$TMP/err" 60)"; return
    fi
    printf -- "$input" > "$TMP/in"
    printf -- "$expected" > "$TMP/exp"
    timeout 10 $IC "$TMP/p.code" < "$TMP/in" > "$TMP/out" 2> "$TMP/ierr"; rc=$?
    if cmp -s "$TMP/exp" "$TMP/out" && [ "$rc" == "$exp_rc" ]; then
        record "$name" 1 ""
    else
        record "$name" 0 "ocekavano [$(short "$TMP/exp" 40)] rc=$exp_rc, dostano [$(short "$TMP/out" 40)] rc=$rc $(short "$TMP/ierr" 50)"
    fi
}

# check NAZEV VSTUP OCEKAVANY_VYSTUP [RC]  <<< program (prolog se pridava sam)
check() {
    { echo 'import ifj26.*'; cat; } > "$TMP/p.ifj26"
    run_case "$@"
}

# check_err NAZEV OCEKAVANY_RC_PREKLADU  <<< program (prolog se pridava sam)
# check_err_raw: program bez automatickeho prologu
check_err_run() {
    local name="$1" exp_rc="$2" crc
    timeout 10 $COMPILER < "$TMP/p.ifj26" > "$TMP/p.code" 2> "$TMP/err"; crc=$?
    if [ $crc -eq "$exp_rc" ]; then record "$name" 1 ""
    else record "$name" 0 "ocekavan kod prekladu $exp_rc, dostano $crc"; fi
}
check_err()     { { echo 'import ifj26.*'; cat; } > "$TMP/p.ifj26"; check_err_run "$@"; }
check_err_raw() { cat > "$TMP/p.ifj26"; check_err_run "$@"; }

section() { echo; echo "=== $1"; }

# ----------------------------------------------------------------------------
section "VYRAZY"

check vyrazy_priorita "" '5 14 20 10 -3 6\n' <<'EOF'
@main def run(): Unit =
    val a = 10 - 3 - 2
    val b = 2 + 3 * 4
    val c = (2 + 3) * 4
    val d = 100 / 5 / 2
    val e = 2 - 5
    val f = (10 - 2) - (3 - 1)
    print(a)
    print(" ")
    print(b)
    print(" ")
    print(c)
    print(" ")
    print(d)
    print(" ")
    print(e)
    print(" ")
    print(f)
    print("\n")
EOF

check vyrazy_dlouhy_retezec "" '210 3628800\n' <<'EOF'
@main def run(): Unit =
    val s = 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 + 9 + 10 + 11 + 12 + 13 + 14 + 15 + 16 + 17 + 18 + 19 + 20
    val p = 1 * 2 * 3 * 4 * 5 * 6 * 7 * 8 * 9 * 10
    print(s)
    print(" ")
    print(p)
    print("\n")
EOF

check vyrazy_zavorky_vnorene "" '57 -1\n' <<'EOF'
@main def run(): Unit =
    val a = ((1 + 2) * (3 + 4) + (5 - 1)) * (2 + 1) - 18
    val b = (((1)))  - (((2)))
    print(a)
    print(" ")
    print(b)
    print("\n")
EOF

check double_vypis "" '0x1.ep+1 0x1p+1 0x1.4p+1 0x1.9p+6 0x1.9p+4 0x1.8p+0\n' <<'EOF'
@main def run(): Unit =
    val a = 1.5 + 2.25
    val b = 0.5 * 4
    val c = 10 / 4.0
    val d = 1e2
    val e = 2.5e1
    val f = 1.5d
    print(a)
    print(" ")
    print(b)
    print(" ")
    print(c)
    print(" ")
    print(d)
    print(" ")
    print(e)
    print(" ")
    print(f)
    print("\n")
EOF

check literaly_podtrzitko "" '1001 1000000\n' <<'EOF'
@main def run(): Unit =
    val a = 1_000 + 1
    val b = 1_000_000
    print(a)
    print(" ")
    print(b)
    print("\n")
EOF

check double_bez_cele_casti "" '0x1p-1\n' <<'EOF'
@main def run(): Unit =
    val a = .5
    print(a)
    print("\n")
EOF

check deleni_int_k_nule "" '3 -3 -3 3\n' <<'EOF'
@main def run(): Unit =
    val x = 0 - 7
    val y = 0 - 2
    val a = 7 / 2
    val b = x / 2
    val c = 7 / y
    val d = x / y
    print(a)
    print(" ")
    print(b)
    print(" ")
    print(c)
    print(" ")
    print(d)
    print("\n")
EOF

check smisene_int_double "" '-0x1.8p+0 0x1.8p+1 0x1.cp+1 0x1.8p+0 0x1.4p+1\n' <<'EOF'
@main def run(): Unit =
    val a = 1 - 2.5
    val b = 2 * 1.5
    val c = 7 / 2.0
    val d = 1 + 0.5
    val e = 5.0 / 2
    print(a)
    print(" ")
    print(b)
    print(" ")
    print(c)
    print(" ")
    print(d)
    print(" ")
    print(e)
    print("\n")
EOF

prog='@main def run(): Unit ='
for e in '1 < 2' '2 < 1' '2 <= 2' '3 <= 2' '3 > 2' '2 > 3' '2 >= 2' '1 >= 2' '2 == 2' '2 == 3' '2 != 3' '2 != 2' \
         '1 == 1.0' '1 < 1.5' '2.5 > 2' '2.0 >= 2' '1.5 != 1.5' \
         '"a" < "b"' '"b" < "a"' '"abc" == "abc"' '"abc" != "abd"' '"a" <= "a"' '"b" >= "c"' '"ab" < "abc"' '"B" < "a"'; do
    prog+=$'\n'"    if $e then"$'\n        print("T")\n    else\n        print("F")'
done
prog+=$'\n    print("\\n")'
check porovnani_vsechny_operatory "" 'TFTFTFTFTFTFTTTTFTFTTTFTT\n' <<< "$prog"

# ----------------------------------------------------------------------------
section "RETEZCE A KOMENTARE"

check retezce_zretezeni "" 'abc|0|x y#z\\w|\n' <<'EOF'
@main def run(): Unit =
    val a = "a" + "b" + "c"
    val e = ""
    val n = strLength(e)
    print(a)
    print("|")
    print(n)
    print("|")
    print("x y#z\\w")
    print("|")
    print("\n")
EOF

check retezce_escape_sekvence "" 'a\nb\tc\\d"e\r' <<'EOF'
@main def run(): Unit =
    print("a\nb\tc\\d\"e\r")
EOF

check retezec_viceradkovy "" 'A\nb\\nc\n' <<'EOF'
@main def run(): Unit =
    print("""A
b\nc""")
    print("\n")
EOF

check komentare "" 'abc\n' <<'EOF'
// komentar pred funkci
@main def run(): Unit = // za hlavickou
    /* blok */ print("a") // x
    /* vnoreny /* uvnitr */ stale */
    print("b")
    /* viceradkovy
       komentar */
    print("c")
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "PROMENNE"

check promenne_var_val_typy "" '10 3 0x1p+1 s ()\n' <<'EOF'
@main def run(): Unit =
    var x = 1
    x = x + 1
    x = x * 5
    var y: Int = 3
    val z: Double = 2
    val s: String = "s"
    val u: Unit = ()
    print(x)
    print(" ")
    print(y)
    print(" ")
    print(z)
    print(" ")
    print(s)
    print(" ")
    print(u)
    print("\n")
EOF

prog='@main def run(): Unit ='; sum=""
for i in $(seq 1 40); do prog+=$'\n'"    val v$i = $i"; sum+="${sum:+ + }v$i"; done
prog+=$'\n'"    val total = $sum"$'\n    print(total)\n    print("\\n")'
check promenne_mnoho_ve_funkci "" '820\n' <<< "$prog"

check promenne_stejne_jmeno_ve_funkcich "" '10 20\n' <<'EOF'
def f(): Int =
    val result = 10
    result

def g(): Int =
    val result = 20
    result

@main def run(): Unit =
    val result = f()
    val other = g()
    print(result)
    print(" ")
    print(other)
    print("\n")
EOF

check promenna_definovana_v_cyklu "" '30\n' <<'EOF'
@main def run(): Unit =
    var i = 0
    var sum = 0
    while i < 5 do
        val sq = i * i
        sum = sum + sq
        i = i + 1
    print(sum)
    print("\n")
EOF

check promenna_ve_vetvich_if_else "" '8 21\n' <<'EOF'
def calc(x: Int): Unit =
    if x < 5 then
        val t = x * 2
        print(t)
    else
        val t = x * 3
        print(t)

@main def run(): Unit =
    calc(4)
    print(" ")
    calc(7)
    print("\n")
EOF

check vnorene_cykly "" '0 1 10 11 \n' <<'EOF'
@main def run(): Unit =
    var i = 0
    while i < 2 do
        var j = 0
        while j < 2 do
            val t = i * 10 + j
            print(t)
            print(" ")
            j = j + 1
        i = i + 1
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "RIZENI TOKU"

check if_else_a_unit_telo "" 'lt10\n' <<'EOF'
@main def run(): Unit =
    val x = 7
    if x < 5 then
        print("small")
    else
        ()
    if x < 10 then
        print("lt10")
    else
        print("ge10")
    print("\n")
EOF

check if_vnorene_v_cyklu_fizzbuzz "" '1 2 Fizz 4 Buzz Fizz 7 8 Fizz Buzz 11 Fizz 13 14 FizzBuzz \n' <<'EOF'
@main def run(): Unit =
    var i = 1
    while i <= 15 do
        if i / 15 * 15 == i then
            print("FizzBuzz")
        else
            if i / 3 * 3 == i then
                print("Fizz")
            else
                if i / 5 * 5 == i then
                    print("Buzz")
                else
                    print(i)
        print(" ")
        i = i + 1
    print("\n")
EOF

check while_nulakrat "" 'ok\n' <<'EOF'
@main def run(): Unit =
    while 1 > 2 do
        print("x")
    print("ok\n")
EOF

check while_klesajici_podminka "" '5 4 3 2 1 \n' <<'EOF'
@main def run(): Unit =
    var n = 5
    while n > 0 do
        print(n)
        print(" ")
        n = n - 1
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "FUNKCE"

check funkce_parametry_ruznych_typu "" '1 0x1p+1 x\n' <<'EOF'
def show(a: Int, b: Double, c: String): Unit =
    print(a)
    print(" ")
    print(b)
    print(" ")
    print(c)
    print("\n")

@main def run(): Unit =
    show(1, 2, "x")
EOF

check funkce_volani_pred_definici "" '42\n' <<'EOF'
@main def run(): Unit =
    val r = twice(21)
    print(r)
    print("\n")

def twice(x: Int): Int = x * 2
EOF

check funkce_jednoradkova_telo "" 'hi 49\n' <<'EOF'
def sq(x: Int): Int = x * x
def hello(): Unit = print("hi")

@main def run(): Unit =
    val a = sq(7)
    hello()
    print(" ")
    print(a)
    print("\n")
EOF

check funkce_unit_konci_definici "" '()\n' <<'EOF'
def f(): Unit =
    val a = 1

@main def run(): Unit =
    val r = f()
    print(r)
    print("\n")
EOF

check funkce_prazdne_radky_a_komentare "" '3\n' <<'EOF'
def f(): Int =
    val a = 1

    // komentar
    val b = 2

    a + b

@main def run(): Unit =
    val r = f()
    print(r)
    print("\n")
EOF

check funkce_zahozeni_vysledku_1000x "" 'ok\n' <<'EOF'
def id(x: Int): Int = x

@main def run(): Unit =
    var i = 0
    while i < 1000 do
        id(i)
        i = i + 1
    print("ok\n")
EOF

check funkce_volani_v_prirazeni "" '8\n' <<'EOF'
def twice(x: Int): Int = x * 2

@main def run(): Unit =
    var x = 0
    x = twice(4)
    print(x)
    print("\n")
EOF

check funkce_main_se_jmenuje_main "" 'm' <<'EOF'
@main def main(): Unit =
    print("m")
EOF

check funkce_jmena_jako_vnitrni_navesti "" 'o25\n' <<'EOF'
def while_start_0(x: Int): Int = x + 1
def ord_fail_0(): Unit = print("o")
def tmp_read(): Int = 5

@main def run(): Unit =
    val arg_0 = 1
    val a = while_start_0(arg_0)
    ord_fail_0()
    val b = tmp_read()
    print(a)
    print(b)
    print("\n")
EOF

check faktorial_ze_spec "5\n" '120\n' <<'EOF'
def factorial(n: Int): Int =
    var result = 1
    var i: Int = n // uvedení typu je nepovinné
    while i > 1 do
        result = result * i
        i = i - 1
    result // poslední výraz v těle funkce určí návratovou hodnotu

@main def runFoo(): Unit =
    val n = readInt()
    val result = factorial(n)
    print(result)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "RETURN A NAVRATOVE HODNOTY"

check return_v_cyklu_a_if "" '8 -1\n' <<'EOF'
def firstOver(limit: Int): Int =
    var i = 0
    while i < 100 do
        if i * i > limit then
            return i
        else
            ()
        i = i + 1
    return 0 - 1

@main def run(): Unit =
    val a = firstOver(50)
    val b = firstOver(100000)
    print(a)
    print(" ")
    print(b)
    print("\n")
EOF

check return_retezec "" 'yes no\n' <<'EOF'
def pick(x: Int): String =
    if x > 0 then
        return "yes"
    else
        return "no"

@main def run(): Unit =
    val a = pick(1)
    val b = pick(0)
    print(a)
    print(" ")
    print(b)
    print("\n")
EOF

check return_int_na_double "" '0x1.4p+2\n' <<'EOF'
def d(): Double =
    return 5

@main def run(): Unit =
    val r = d()
    print(r)
    print("\n")
EOF

check return_v_unit_funkci_zahodi_hodnotu "" '()\n' <<'EOF'
def f(): Unit =
    return 5

@main def run(): Unit =
    val r = f()
    print(r)
    print("\n")
EOF

check posledni_vyraz_int_na_double "" '0x1p+2\n' <<'EOF'
def g(x: Int): Double =
    x * 2

@main def run(): Unit =
    val r = g(2)
    print(r)
    print("\n")
EOF

check parametr_double_z_promenne_int "" '0x1.8p+1\n' <<'EOF'
def f(x: Double): Unit =
    print(x)

@main def run(): Unit =
    val i = 3
    f(i)
    print("\n")
EOF

check return_s_volanim_funkce "" '7\n' <<'EOF'
def inner(x: Int): Int = x + 1

def outer(x: Int): Int =
    return inner(x)

@main def run(): Unit =
    val r = outer(6)
    print(r)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "REKURZE"

check rekurze_faktorial "" '3628800\n' <<'EOF'
def fact(n: Int): Int =
    if n < 2 then
        return 1
    else
        val m = n - 1
        val r = fact(m)
        return n * r

@main def run(): Unit =
    val r = fact(10)
    print(r)
    print("\n")
EOF

check rekurze_fibonacci "" '610\n' <<'EOF'
def fib(n: Int): Int =
    if n < 2 then
        return n
    else
        val a = n - 1
        val b = n - 2
        val x = fib(a)
        val y = fib(b)
        return x + y

@main def run(): Unit =
    val r = fib(15)
    print(r)
    print("\n")
EOF

check rekurze_gcd "" '6\n' <<'EOF'
def gcd(a: Int, b: Int): Int =
    if b == 0 then
        return a
    else
        val r = a - a / b * b
        return gcd(b, r)

@main def run(): Unit =
    val r = gcd(48, 18)
    print(r)
    print("\n")
EOF

check rekurze_vzajemna "" '1 0\n' <<'EOF'
def isEven(n: Int): Int =
    if n == 0 then
        return 1
    else
        val m = n - 1
        return isOdd(m)

def isOdd(n: Int): Int =
    if n == 0 then
        return 0
    else
        val m = n - 1
        return isEven(m)

@main def run(): Unit =
    val a = isEven(10)
    val b = isEven(7)
    print(a)
    print(" ")
    print(b)
    print("\n")
EOF

check rekurze_hluboka_2000 "" '2001000\n' <<'EOF'
def sumTo(n: Int): Int =
    if n == 0 then
        return 0
    else
        val m = n - 1
        val r = sumTo(m)
        return n + r

@main def run(): Unit =
    val r = sumTo(2000)
    print(r)
    print("\n")
EOF

check rekurze_ackermann "" '9\n' <<'EOF'
def ack(m: Int, n: Int): Int =
    if m == 0 then
        return n + 1
    else
        if n == 0 then
            val m1 = m - 1
            return ack(m1, 1)
        else
            val n1 = n - 1
            val inner = ack(m, n1)
            val m1 = m - 1
            return ack(m1, inner)

@main def run(): Unit =
    val r = ack(2, 3)
    print(r)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "VESTAVENE FUNKCE: VSTUP"

read7='@main def run(): Unit =
    val a = readInt()
    val b = readInt()
    val c = readInt()
    val d = readInt()
    val e = readInt()
    val f = readInt()
    val g = readInt()
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print(e)
    print("|")
    print(f)
    print("|")
    print(g)
    print("|")'
check readInt_varianty '42\n-7\nabc\n12 \n\n3.5\n' '42|-7|0|0|0|0|0|' <<< "$read7"

check readDouble_varianty '2.5\n3\n-1.5\nxyz\n' '0x1.4p+1|0x1.8p+1|-0x1.8p+0|0x0p+0|0x0p+0|' <<'EOF'
@main def run(): Unit =
    val a = readDouble()
    val b = readDouble()
    val c = readDouble()
    val d = readDouble()
    val e = readDouble()
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print(e)
    print("|")
EOF

check readLine_varianty 'abc\ndef' 'abc\n|def||' <<'EOF'
@main def run(): Unit =
    val a = readLine()
    val b = readLine()
    val c = readLine()
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
EOF

check readLine_delka_vcetne_LF 'abc\n' '4\n' <<'EOF'
@main def run(): Unit =
    val a = readLine()
    val n = strLength(a)
    print(n)
    print("\n")
EOF

check soucet_ze_vstupu '1\n2\n3\n' '6\n' <<'EOF'
@main def run(): Unit =
    val a = readInt()
    val b = readInt()
    val c = readInt()
    val s = a + b + c
    print(s)
    print("\n")
EOF

check pocet_radku_do_EOF 'a\nb\nc\n' '3\n' <<'EOF'
@main def run(): Unit =
    var count = 0
    var line = readLine()
    var n = strLength(line)
    while n > 0 do
        count = count + 1
        line = readLine()
        n = strLength(line)
    print(count)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "VESTAVENE FUNKCE: RETEZCE A CISLA"

check toStr_varianty "" '-5|2.50|str|()|0.33|10000000000.00|\n' <<'EOF'
@main def run(): Unit =
    val i = 0 - 5
    val d = 2.5
    val s = "str"
    val u = ()
    val third = 1.0 / 3
    val big = 1e10
    val a = toStr(i)
    val b = toStr(d)
    val c = toStr(s)
    val e = toStr(u)
    val f = toStr(third)
    val g = toStr(big)
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(e)
    print("|")
    print(f)
    print("|")
    print(g)
    print("|")
    print("\n")
EOF

check toInt_osekava "" '3|2|-3|0|\n' <<'EOF'
@main def run(): Unit =
    val x = 0.0 - 3.99
    val a = toInt(3.99)
    val b = toInt(2.0)
    val c = toInt(x)
    val d = toInt(0.5)
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print("\n")
EOF

check strLength_a_subStr_ok "" '0|3|3|hello||ell|o|\n' <<'EOF'
@main def run(): Unit =
    val n0 = strLength("")
    val n1 = strLength("abc")
    val n2 = strLength("a b")
    val a = subStr("hello", 0, 5)
    val b = subStr("hello", 1, 1)
    val c = subStr("hello", 1, 4)
    val d = subStr("hello", 4, 5)
    print(n0)
    print("|")
    print(n1)
    print("|")
    print(n2)
    print("|")
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print("\n")
EOF

for spec in 'zaporny_start|val m = 0 - 1|subStr("abc", m, 2)' \
            'zaporny_konec|val m = 0 - 1|subStr("abc", 0, m)' \
            'start_vetsi_nez_konec|val m = 0|subStr("abc", 2, 1)' \
            'start_rovno_delce|val m = 0|subStr("abc", 3, 3)' \
            'konec_za_retezcem|val m = 0|subStr("abc", 0, 4)' \
            'prazdny_retezec|val m = 0|subStr("", 0, 0)'; do
    IFS='|' read -r nm setup call <<< "$spec"
    check "subStr_chyba_40_$nm" "" "" 40 <<< "@main def run(): Unit =
    $setup
    val r = $call
    print(\"nedosazitelne\")"
done

check ord_varianty "" '65|99|-1|-1|-1|32|35|92|\n' <<'EOF'
@main def run(): Unit =
    val m = 0 - 1
    val a = ord("A", 0)
    val b = ord("abc", 2)
    val c = ord("", 0)
    val d = ord("abc", 3)
    val e = ord("abc", m)
    val f = ord(" ", 0)
    val g = ord("#", 0)
    val h = ord("\\", 0)
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print(e)
    print("|")
    print(f)
    print("|")
    print(g)
    print("|")
    print(h)
    print("|")
    print("\n")
EOF

check chr_varianty "" 'A|a|#| |\\|\n|\n' <<'EOF'
@main def run(): Unit =
    val a = chr(65)
    val b = chr(97)
    val c = chr(35)
    val d = chr(32)
    val e = chr(92)
    val f = chr(10)
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print(e)
    print("|")
    print(f)
    print("|")
    print("\n")
EOF

check chr_chyba_58_nad_127 "" "" 58 <<'EOF'
@main def run(): Unit =
    val r = chr(128)
    print("nedosazitelne")
EOF

check chr_chyba_58_zaporne "" "" 58 <<'EOF'
@main def run(): Unit =
    val m = 0 - 1
    val r = chr(m)
    print("nedosazitelne")
EOF

check print_vraci_unit "" 'x()()\n' <<'EOF'
@main def run(): Unit =
    val r = print("x")
    print(r)
    print(())
    print("\n")
EOF

check deleni_nulou_int_57 "" "" 57 <<'EOF'
@main def run(): Unit =
    val z = 0
    val r = 1 / z
    print("nedosazitelne")
EOF

check deleni_nulou_double_57 "" "" 57 <<'EOF'
@main def run(): Unit =
    val z = 0.0
    val r = 1.0 / z
    print("nedosazitelne")
EOF

# ----------------------------------------------------------------------------
section "ZNAME NEDOSTATKY (KNOWN)"

check KNOWN_unarni_minus "" '-5 -3 -0x1.4p+1 5 -5 -6\n' <<'EOF'
@main def run(): Unit =
    val a = -5
    val b = 3
    val c = -b
    val d = -2.5
    val e = 2 - -3
    val f = -(2 + 3)
    val g = - 2 * 3
    print(a)
    print(" ")
    print(c)
    print(" ")
    print(d)
    print(" ")
    print(e)
    print(" ")
    print(f)
    print(" ")
    print(g)
    print("\n")
EOF

check KNOWN_vyraz_zacina_literalem "" '2\n' <<'EOF'
def f(x: Int): Int =
    val y = x + 1
    0 + y

@main def run(): Unit =
    val r = f(1)
    print(r)
    print("\n")
EOF

check KNOWN_vyraz_zacina_zavorkou "" '6\n' <<'EOF'
def f(a: Int, b: Int): Int =
    (a + b) * 2

@main def run(): Unit =
    val r = f(1, 2)
    print(r)
    print("\n")
EOF

check KNOWN_return_bez_hodnoty "" 'a' <<'EOF'
def f(): Unit =
    print("a")
    return
    print("b")

@main def run(): Unit =
    f()
EOF

check KNOWN_main_na_samostatnem_radku "" 'ok' <<'EOF'
@main
def run(): Unit =
    print("ok")
EOF

check KNOWN_stredniky "" '3\n' <<'EOF'
@main def run(): Unit =
    val a = 1; val b = 2; val c = a + b
    print(c)
    print("\n")
EOF

check KNOWN_shadowing "" '1001' <<'EOF'
@main def run(): Unit =
    val x = 1
    if x < 5 then
        val x = 100
        print(x)
    else
        ()
    print(x)
EOF

check KNOWN_navratovy_typ_odvozen "" '6\n' <<'EOF'
def noType(x: Int) = x + 5

@main def run(): Unit =
    val r = noType(1)
    print(r)
    print("\n")
EOF

check KNOWN_prirazeni_do_double_promenne "" '0x1p+1\n' <<'EOF'
@main def run(): Unit =
    var d: Double = 1.5
    d = 2
    print(d)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "ROZSIRENI, KTERA UZ GENERATOR/PARSER CASTECNE UMI (EXT)"

check EXT_funexp_vnorena_volani "" '10\n' <<'EOF'
def add(a: Int, b: Int): Int = a + b

@main def run(): Unit =
    print(toStr(add(add(1, 2), add(3, 4))))
    print("\n")
EOF

check EXT_funexp_priklad_ze_spec '3\n' '50\n' <<'EOF'
def factorial(n: Int): Int =
    var result = 1
    var i = n
    while i > 1 do
        result = result * i
        i = i - 1
    result

@main def run(): Unit =
    val result = 2 * factorial(readInt() + 1)
    print(toStr(result + strLength(subStr("abcd", 1, 3))))
    print("\n")
EOF

check EXT_funexp_vyraz_v_argumentu "" '3\n' <<'EOF'
@main def run(): Unit =
    print(1 + 2)
    print("\n")
EOF

check EXT_booltheen_else_if "" 'abc\n' <<'EOF'
def grade(x: Int): Unit =
    if x < 3 then
        print("a")
    else if x < 10 then
        print("b")
    else
        print("c")

@main def run(): Unit =
    grade(1)
    grade(5)
    grade(50)
    print("\n")
EOF

check EXT_booltheen_if_bez_else_na_konci_funkce "" 'small\n' <<'EOF'
def f(x: Int): Unit =
    if x < 5 then
        print("small")

@main def run(): Unit =
    f(1)
    f(9)
    print("\n")
EOF

# ----------------------------------------------------------------------------
section "CHYBY PREKLADU: SYNTAX (kod 2)"

echo '@main def run(): Unit =
    print("x")' | check_err_raw chyba2_chybi_prolog 2
printf 'import ifj26.*\nimport ifj26.*\n@main def run(): Unit =\n    print("x")\n' | check_err_raw chyba2_dvojity_prolog 2
check_err chyba2_prikaz_mimo_funkci 2 <<'EOF'
print("x")
@main def run(): Unit =
    print("y")
EOF
check_err chyba2_chybi_do 2 <<'EOF'
@main def run(): Unit =
    while 1 < 2
        print("x")
EOF
check_err chyba2_chybi_then 2 <<'EOF'
@main def run(): Unit =
    if 1 < 2
        print("x")
    else
        print("y")
EOF
check_err KNOWN_chyba2_chybi_else_v_zakladu_bez_BOOLTHEN 2 <<'EOF'
@main def run(): Unit =
    if 1 < 2 then
        print("x")
    print("y")
EOF
check_err chyba2_val_bez_rovnitka 2 <<'EOF'
@main def run(): Unit =
    val x 5
EOF
check_err chyba2_val_bez_inicializace 2 <<'EOF'
@main def run(): Unit =
    val x
EOF
check_err chyba2_prazdny_blok 2 <<'EOF'
@main def run(): Unit =
    while 1 < 2 do
    print("x")
EOF
check_err chyba2_neuzavrena_zavorka 2 <<'EOF'
@main def run(): Unit =
    val x = (1 + 2
EOF
check_err chyba2_else_bez_if 2 <<'EOF'
@main def run(): Unit =
    else
        print("x")
EOF
check_err chyba2_klicove_slovo_jako_jmeno 2 <<'EOF'
@main def run(): Unit =
    val while = 1
EOF
check_err chyba2_chybi_telo_funkce 2 <<'EOF'
@main def run(): Unit =
EOF

section "CHYBY PREKLADU: LEXIKA (kod 1; parser dnes vraci 1 pro vse)"

check_err KNOWN_chyba1_neznamy_znak 1 <<'EOF'
@main def run(): Unit =
    val x = 5 $ 3
EOF
printf 'import ifj26.*\n@main def run(): Unit =\n    print("abc\n' | check_err_raw KNOWN_chyba1_neukonceny_retezec 1
printf 'import ifj26.*\n/* neukonceny\n@main def run(): Unit =\n    print("x")\n' | check_err_raw KNOWN_chyba1_neukonceny_komentar 1
printf 'import ifj26.*\n@main def run(): Unit =\n\tprint("x")\n' | check_err_raw KNOWN_chyba1_tabulator_v_odsazeni 1
check_err KNOWN_chyba1_chybna_escape_sekvence 1 <<'EOF'
@main def run(): Unit =
    print("a\qb")
EOF
check_err KNOWN_chyba1_nula_na_zacatku_cisla 1 <<'EOF'
@main def run(): Unit =
    val x = 012
EOF

section "CHYBY PREKLADU: SEMANTIKA (zatim neimplementovana)"

sem() { # NAZEV KOD  (telo programu na stdin)
    check_err "KNOWN_chyba$2_$1" "$2"
}
sem nedefinovana_promenna 3 <<'EOF'
@main def run(): Unit =
    print(x)
EOF
sem promenna_pred_definici 3 <<'EOF'
@main def run(): Unit =
    val y = x
    val x = 1
EOF
sem promenna_mimo_rozsah 3 <<'EOF'
@main def run(): Unit =
    if 1 < 2 then
        val t = 1
    else
        ()
    print(t)
EOF
sem nedefinovana_funkce 3 <<'EOF'
@main def run(): Unit =
    nothere(1)
EOF
sem chybi_main 3 <<'EOF'
def f(): Unit = print("x")
EOF
sem redefinice_promenne 4 <<'EOF'
@main def run(): Unit =
    val x = 1
    val x = 2
EOF
sem redefinice_funkce 4 <<'EOF'
def f(): Int = 1
def f(): Int = 2
@main def run(): Unit =
    print("x")
EOF
sem dve_main 4 <<'EOF'
@main def a(): Unit = print("a")
@main def b(): Unit = print("b")
EOF
sem stejne_parametry 4 <<'EOF'
def f(a: Int, a: Int): Int = a
@main def run(): Unit =
    print("x")
EOF
sem redefinice_parametru_promennou 4 <<'EOF'
def f(a: Int): Int =
    val a = 2
    a
@main def run(): Unit =
    print("x")
EOF
sem pocet_argumentu 5 <<'EOF'
def f(a: Int): Int = a
@main def run(): Unit =
    val r = f(1, 2)
EOF
sem typ_argumentu 5 <<'EOF'
def f(a: Int): Int = a
@main def run(): Unit =
    val r = f("x")
EOF
sem double_misto_int_parametru 5 <<'EOF'
def f(a: Int): Int = a
@main def run(): Unit =
    val r = f(2.5)
EOF
sem main_s_parametrem 5 <<'EOF'
@main def run(a: Int): Unit = print("x")
EOF
sem builtin_pocet_argumentu 5 <<'EOF'
@main def run(): Unit =
    val r = readInt(1)
EOF
sem builtin_typ_argumentu 5 <<'EOF'
@main def run(): Unit =
    val r = strLength(5)
EOF
sem soucet_int_string 6 <<'EOF'
@main def run(): Unit =
    val r = 1 + "a"
EOF
sem prirazeni_jineho_typu 6 <<'EOF'
@main def run(): Unit =
    var x = 1
    x = "a"
EOF
sem inicializace_double_do_int 6 <<'EOF'
@main def run(): Unit =
    val x: Int = 2.5
EOF
sem navratovy_typ 6 <<'EOF'
def f(): Int = "a"
@main def run(): Unit =
    print("x")
EOF
sem main_navratovy_typ 6 <<'EOF'
@main def run(): Int = 1
EOF
sem podminka_neni_boolean 6 <<'EOF'
@main def run(): Unit =
    if 1 then
        print("x")
    else
        ()
EOF
sem porovnani_int_string 6 <<'EOF'
@main def run(): Unit =
    if 1 == "a" then
        print("x")
    else
        ()
EOF
sem rekurze_bez_typu 6 <<'EOF'
def f(n: Int) = f(n)
@main def run(): Unit =
    print("x")
EOF
sem return_bez_typu 6 <<'EOF'
def f(n: Int) =
    return n
@main def run(): Unit =
    print("x")
EOF
sem prirazeni_do_val 7 <<'EOF'
@main def run(): Unit =
    val x = 1
    x = 2
EOF
sem prirazeni_do_parametru 7 <<'EOF'
def f(a: Int): Int =
    a = 2
    a
@main def run(): Unit =
    print("x")
EOF
sem return_bez_hodnoty_v_int_funkci 10 <<'EOF'
def f(): Int =
    return
@main def run(): Unit =
    print("x")
EOF

# ----------------------------------------------------------------------------
echo
echo "=============================================================="
echo "ZAKLAD:     OK $pass   SELHALO $fail"
echo "KNOWN:      stale selhava $known   uz funguje $fixed"
echo "ROZSIRENI:  OK $ext_ok   SELHALO $ext_fail"
[ $fail -eq 0 ]
