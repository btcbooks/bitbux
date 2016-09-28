Bitbux script fixtures
======================

valid.txt    cases for which VerifyScript(scriptSig, scriptPubKey) succeeds
invalid.txt  cases for which it fails

Format
------

One case per line, three fields separated by " | " (space, bar, space):

    scriptSig_hex | scriptPubKey_hex | comment

Both scripts are raw script bytes in hex, lower case, without separators. A
field may be empty, which stands for the empty script; the line then starts
with " | " or has two spaces between the bars. The comment runs to the end of
the line and never contains a bar. Lines starting with "#" and blank lines
are ignored. Some lines are long: the size limit cases carry scripts of ten
thousand bytes.

A reader splits each line at the first two bars, trims the fields, decodes
the hex and calls VerifyScript with a signature checker that is never
consulted: no case executes a signature operation, so the outcome does not
depend on any transaction.

Rules the cases rely on
-----------------------

Operation codes are the ones of modules/script/include/script_opcodes.h:

    00        pushes the empty string
    01..4b    push that many following bytes
    4c 4d 4e  push with a 1, 2 or 4 byte little-endian length
    4f        pushes -1 (the byte 81)
    50..5f    push the numbers 1 to 16
    60..66    NOP IF NOTIF ELSE ENDIF VERIFY RETURN
    70..7f    DUP DROP SWAP OVER ROT PICK ROLL DEPTH SIZE NIP TUCK 2DUP 2DROP
              TOALT FROMALT IFDUP
    80 81     EQUAL EQUALVERIFY
    90..a3    ADD SUB NEGATE ABS NOT 0NOTEQUAL 1ADD 1SUB BOOLAND BOOLOR
              NUMEQUAL NUMEQUALVERIFY NUMNOTEQUAL LESSTHAN GREATERTHAN
              LESSTHANOREQUAL GREATERTHANOREQUAL MIN MAX WITHIN
    b0..b3    RIPEMD160 SHA256 HASH160 HASH256

Evaluation:

  * The input script must consist of pushes only (bytes 00 to 5f). It is
    run first, then the output script runs on the same stack. The alternate
    stack and the conditional state start fresh for each script.
  * The result is the truth value of the top element after both scripts. An
    empty stack is a failure. A value is false when all its bytes are zero,
    where the last byte may also be 80 (negative zero).
  * Numbers are little-endian with the sign in the top bit of the last
    byte; zero is the empty string. An operand must be at most four bytes
    and must be the shortest encoding of its value. A result may be longer.
  * "a b SUB" is a - b; "a b LESSTHAN" is a < b; "x min max WITHIN" is
    min <= x < max.
  * PICK and ROLL take the depth from the top of the stack, 0 naming the
    element directly below the depth operand.
  * IF and NOTIF pop one value when they are executed. Inside a branch that
    is not taken nothing is executed, so RETURN and unassigned bytes there
    do not fail the script; conditionals must still balance.
  * Limits (modules/core/include/core_limits.h): a push of at most 512
    bytes, a script of at most 10000 bytes, at most 200 operations above
    5f per script, at most 512 elements on the stack and the alternate
    stack together.

Signature operations (b4 to b7) are left out on purpose: they need a
transaction. The transaction fixtures under ../txs/ cover that path.

The expected digests in the hash cases come from the same reference
computation as ../hashes.txt.
# refactor ECDSA nonce handling
# document descriptor parse under load
# drop coinbase split
# optimize ECDSA nonce handling
