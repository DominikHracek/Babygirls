#!/bin/bash
# Testy generatoru IFJcode26. Pouziti:
#   ./run_tests.sh                       (predpoklada ./compiler a ./ic26int)
#   COMPILER=./compiler IC=~/Downloads/ic26int-linux-x86_64 ./run_tests.sh
# Test s prefixem KNOWN je zname selhani (ceka na opravu parseru/semantiky).
COMPILER=${COMPILER:-./compiler}
IC=${IC:-./ic26int}
TMP=$(mktemp -d)
pass=0; fail=0; known=0

# check NAZEV VSTUP OCEKAVANY_VYSTUP OCEKAVANY_RC <<< program
check() {
    local name="$1" input="$2" expected="$3" exp_rc="${4:-0}"
    cat > "$TMP/p.ifj26"
    if ! $COMPILER < "$TMP/p.ifj26" > "$TMP/p.code" 2> "$TMP/err"; then
        result="FAIL (preklad skoncil chybou: $(head -c 80 "$TMP/err"))"
    else
        out=$(printf "$input" | $IC "$TMP/p.code" 2> "$TMP/ierr"; echo "rc=$?")
        # koncove konce radku se pri porovnani ignoruji
        got="$(printf '%s' "${out%rc=*}")"; got_rc="${out##*rc=}"
        if [ "$got" == "$(printf "$expected")" ] && [ "$got_rc" == "$exp_rc" ]; then
            result="OK"
        else
            result="FAIL (ocekavano [$(printf "$expected" | head -c 60)] rc=$exp_rc, dostano [$(printf '%s' "$got" | head -c 60)] rc=$got_rc; $(head -c 60 "$TMP/ierr"))"
        fi
    fi
    if [ "$result" == "OK" ]; then pass=$((pass+1));
    elif [[ "$name" == KNOWN* ]]; then known=$((known+1)); else fail=$((fail+1)); fi
    printf '%-28s %s\n' "$name" "$result"
}

check priorita_a_asociativita "" "5\n14\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(10 - 3 - 2)
    print("\n")
    print(2 + 3 * 4)
    print("\n")
EOF

check faktorial_ze_spec "5\n" "120\n" 0 <<'EOF'
import ifj26.*

def factorial(n: Int): Int =
    var result = 1
    var i: Int = n
    while i > 1 do
        result = result * i
        i = i - 1
    result

@main def runFoo(): Unit =
    val n = readInt()
    val result = factorial(n)
    print(result)
    print("\n")
EOF

check vnorena_volani "" "10\n720\n" 0 <<'EOF'
import ifj26.*
def add(a: Int, b: Int): Int = a + b
def fact(n: Int): Int =
    var r = 1
    var i = n
    while i > 1 do
        r = r * i
        i = i - 1
    r
@main def run(): Unit =
    print(add(add(1, 2), add(3, 4)))
    print("\n")
    print(fact(fact(3)))
    print("\n")
EOF

check int_na_double "" "0x1.4p+1\n0x1.4p+2\n-0x1.8p+0\n" 0 <<'EOF'
import ifj26.*
def half(x: Double): Double = x / 2
def g(): Double = 5
@main def run(): Unit =
    print(half(5))
    print("\n")
    print(g())
    print("\n")
    print(1 - 2.5)
    print("\n")
EOF

check double_promenna "" "0x1.4p+2\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    val d: Double = 5
    print(d)
    print("\n")
EOF

check celociselne_deleni "" "3\n-3\n3.50\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(toStr(7 / 2))
    print("\n")
    print(toStr(0 - 7 / 2))
    print("\n")
    print(toStr(7 / 2.0))
    print("\n")
EOF

check porovnani "" "true true false\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(1 == 1.0)
    print(" ")
    print("a" < "b")
    print(" ")
    print(3 != 3)
    print("\n")
EOF

check retezce_a_builtiny "" "5 65 -1 B bcd\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(strLength("hello"))
    print(" ")
    print(ord("A", 0))
    print(" ")
    print(ord("A", 5))
    print(" ")
    print(chr(66))
    print(" ")
    print(subStr("abcdef", 1, 4))
    print("\n")
EOF

check escape_sekvence "" "a\nb\tc\\\\d\"e" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print("a\nb\tc\\d\"e")
EOF

check substr_chyba_40 "" "" 40 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(subStr("abc", 2, 1))
EOF

check chr_mimo_rozsah_58 "" "" 58 <<'EOF'
import ifj26.*
@main def run(): Unit =
    print(chr(200))
EOF

check cteni_pri_EOF "" "0|0.00|" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    val a = readInt()
    val b = readDouble()
    print(toStr(a) + "|" + toStr(b) + "|")
EOF

check vnorene_cykly "" "0 1 10 11 " 0 <<'EOF'
import ifj26.*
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
EOF

check if_bez_else "" "small\n" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    val x = 1
    if x < 5 then
        print("small")
    print("\n")
EOF

check unit_funkce "" "in f()" 0 <<'EOF'
import ifj26.*
def f(): Unit =
    print("in f")
@main def run(): Unit =
    print(f())
EOF

check unit_explicitni_vyraz "" "()" 0 <<'EOF'
import ifj26.*
def u(): Unit = 1 + 2
@main def run(): Unit =
    print(u())
EOF

check KNOWN_navratovy_typ_odvozen "" "6" 0 <<'EOF'
import ifj26.*
def noType(x: Int) = x + 5
@main def run(): Unit =
    print(noType(1))
EOF

check KNOWN_shadowing "" "1001" 0 <<'EOF'
import ifj26.*
@main def run(): Unit =
    val x = 1
    if x < 5 then
        val x = 100
        print(x)
    print(x)
EOF

echo
echo "OK: $pass   SELHALO: $fail   ZNAME SELHANI (KNOWN): $known"
rm -rf "$TMP"
[ $fail -eq 0 ]
