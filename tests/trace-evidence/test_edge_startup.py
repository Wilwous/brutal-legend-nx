# SPDX-License-Identifier: GPL-3.0-only
"""Host protocol controls only. Never used as execution evidence."""
import unittest
from edge_xex_probe import FINAL
from edge_startup import check, BASE, ENTRY, END_PC, MISMATCH_PC, DATA, INITIAL

ID = 'ab'*16


def model(mismatch=False):
    lines = []
    epoch = 1

    def emit(tag, *values):
        fields = ' '.join(f'{v:x}' for v in values + (0,)*(6-len(values)))
        lines.append(f'{ID} {len(lines)+1} {tag} {epoch} {fields}\n')

    emit('FIXED', BASE, 0x50000, 3)
    emit('OWN', BASE, 0x50000)
    emit('MATERIALIZED', BASE)
    for page in (0x82020000, 0x82030000):
        epoch += 1
        emit('PROTECT', page, 65536, 3)
    emit('LOADED', BASE)
    for tag in ('TLS_READY', 'ATTACH_BEGIN', 'ATTACH_END', 'APC_BEGIN', 'APC_END'):
        emit(tag, 6, ENTRY, 0x9000, 0xa000, 256)

    def sample(tag, pc, n):
        emit(tag, 6, pc, 0x8000, 0x9000, n, 1)
        for ea, value in zip((DATA, DATA+4), INITIAL):
            emit('PAGE', ea, 0x80000000, BASE, 0x50000, 3, 3)
            if tag == 'ENTRY':
                emit('BYTES', ea, value)

    sample('ENTRY', ENTRY, 1)
    count = 17 if mismatch else 34
    records = ['I 00000000 00000000 00000000']*count
    records[1] = 'S 82010000 00007F80 00008000'
    for i, n in enumerate((9, 12, 23, 26, 29, 32)):
        if n > count:
            break
        op = 'LLSSLL'[i]
        pc = ENTRY+(24, 32, 72, 80, 88, 96)[i]
        ea = DATA+4*(i % 2)
        value = (INITIAL+FINAL+FINAL)[i]
        records[n-1] = f'{op} {pc:08X} {ea:08X} {value:08X}'
        sample('STORE' if op == 'S' else 'LOAD', pc, n)
    stop = MISMATCH_PC if mismatch else END_PC
    sample('STOP', stop, count)
    emit('END', 6, stop, count)
    return ''.join(lines), '\n'.join(['BEGIN', *records, 'END'])


class Startup(unittest.TestCase):
    def test_pair(self):
        for mismatch in (False, True):
            text, producer = model(mismatch)
            self.assertEqual(check(text, ID, producer, mismatch), 2 if mismatch else 6)

    def test_refusals(self):
        text, producer = model()
        for old, new in [
            ('FIXED 1 82000000 50000 3', 'FIXED 1 82000000 50000 1'),
            ('OWN', 'FOREIGN'), ('50000 3 3', '50000 1 3'),
            ('50000 3 3', '50000 3 1'), ('11223344', '11223345'),
            ('TLS_READY', 'UNKNOWN'), ('a000 100', '0 100'),
            ('APC_BEGIN', 'APC_END'), ('ENTRY 3 6', 'ENTRY 3 7'),
            ('8000 9000', '8000 9010'), ('8000 9000', '8010 9000'),
            ('LOAD 3', 'LOAD 4'), ('LOAD 3', 'RELEASE 4'),
            ('STORE 3', 'LOAD 3'), (ID, '0'*32), (' 2 OWN', ' 3 OWN'),
            ('9000 9 1', '9000 9 0'), ('9000 9 1', '9000 a 1'),
            ('END 3 6', 'END 3 7')
        ]:
            with self.subTest(old=old, new=new):
                bad = text.replace(old, new, 1)
                self.assertNotEqual(bad, text)
                with self.assertRaises(ValueError):
                    check(bad, ID, producer, False)

    def test_matching_but_wrong_observer_pc(self):
        text, producer = model()
        with self.assertRaisesRegex(ValueError, 'observer/write/readback'):
            check(text.replace('82010018', '8201001c'), ID,
                  producer.replace('82010018', '8201001C'), False)

    def test_incomplete(self):
        text, producer = model()
        lines = text.splitlines(True)
        for bad in (text[:-1], text+lines[-1], ''.join(lines[:-1]),
                    ''.join(lines[:14]+lines[15:]), ''.join(lines[:17]+lines[16:])):
            with self.assertRaises(ValueError):
                check(bad, ID, producer, False)

    def test_lost_or_wrong_operand(self):
        text, producer = model()
        for bad in (producer.replace('55667788', '55667789', 1),
                    '\n'.join(producer.splitlines()[:9]+producer.splitlines()[10:])):
            with self.assertRaises(ValueError):
                check(text, ID, bad, False)


if __name__ == '__main__':
    unittest.main()
