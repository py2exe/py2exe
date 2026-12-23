import louis_tables
from louis_py import Translator

translator = Translator(["en-ueb-g1.ctb"], provider=louis_tables)
braille = translator.translate("hello world")
print(ascii(braille))

assert braille == "\u2813\u2811\u2807\u2807\u2815\u2800\u283a\u2815\u2817\u2807\u2819"
