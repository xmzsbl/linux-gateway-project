"""Exercise the actual SQL in memory; never open the project databases."""
import sqlite3
from pathlib import Path

sql = Path(__file__).with_name('pending_limit.sql').read_text(encoding='utf-8')
db = sqlite3.connect(':memory:')
try:
    db.execute("CREATE TABLE measurements (id INTEGER PRIMARY KEY, delivery_state TEXT NOT NULL DEFAULT 'pending')")
    db.executescript(sql)
    db.executemany('INSERT INTO measurements DEFAULT VALUES', [()] * 1000)
    db.commit()
    print('PASS: 1000 pending records accepted')
    try:
        db.execute('INSERT INTO measurements DEFAULT VALUES')
    except sqlite3.IntegrityError as exc:
        assert 'pending queue full' in str(exc), str(exc)
        db.rollback()
    else:
        raise AssertionError('overflow was not rejected')
    assert db.execute('SELECT COUNT(*) FROM measurements').fetchone()[0] == 1000
    print('PASS: overflow rejected; existing records preserved')
    db.execute("UPDATE measurements SET delivery_state='confirmed' WHERE id=1")
    db.execute('INSERT INTO measurements DEFAULT VALUES')
    db.commit()
    assert db.execute("SELECT COUNT(*) FROM measurements WHERE delivery_state='pending'").fetchone()[0] == 1000
    assert db.execute('SELECT COUNT(*) FROM measurements').fetchone()[0] == 1001
    print('PASS: confirming one record frees one pending slot')
finally:
    db.close()
