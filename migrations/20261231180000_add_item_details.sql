ALTER TABLE item
    ADD COLUMN medium          TEXT NOT NULL DEFAULT '',
    ADD COLUMN dimensions      TEXT NOT NULL DEFAULT '',
    ADD COLUMN year            INT CHECK (year BETWEEN 1 AND 9999),
    ADD COLUMN sku             TEXT NOT NULL DEFAULT '',
    ADD COLUMN edition         TEXT NOT NULL DEFAULT '',
    ADD COLUMN orientation     TEXT NOT NULL DEFAULT 'portrait'
        CHECK (orientation IN ('portrait', 'landscape', 'square')),
    ADD COLUMN availability    TEXT NOT NULL DEFAULT 'available'
        CHECK (availability IN ('available', 'reserved', 'sold', 'prints_only')),
    ADD COLUMN artist_note     TEXT NOT NULL DEFAULT '',
    ADD COLUMN scripture_quote TEXT NOT NULL DEFAULT '',
    ADD COLUMN image_alt       TEXT NOT NULL DEFAULT '',
    ADD COLUMN meta_title      TEXT NOT NULL DEFAULT '',
    ADD COLUMN focus_keyword   TEXT NOT NULL DEFAULT '',
    ALTER COLUMN description SET DEFAULT '',
    ALTER COLUMN meta_description SET DEFAULT '',
    ALTER COLUMN shipping_profile_id DROP NOT NULL;

ALTER TABLE media
    ADD COLUMN alt TEXT NOT NULL DEFAULT '';
