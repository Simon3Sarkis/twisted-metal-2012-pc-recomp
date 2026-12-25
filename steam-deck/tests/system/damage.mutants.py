[
    ('files', '!memcmp(b, d.wrong, 16)', 'true', 'damage'),
    ('files', 'if (name == d.file)', 'if (name.ends_with("park.psarc"))', 'damage'),
    ('files', 'std::max(at, f.damage->at)', 'at', 'damage'),
    ('files', 'std::min(at + done, f.damage->at + 16)', 'f.damage->at + 16', 'damage'),
    ('files', 'f.damage->right[x - f.damage->at]', 'f.damage->right[x - at]', 'damage'),
    ('files', '0x854DFE0', '0x854DFE1', 'damage'),
]
