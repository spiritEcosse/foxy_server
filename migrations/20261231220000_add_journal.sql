-- About 200 words a minute, and never less than one minute.
CREATE FUNCTION reading_minutes(body JSONB) RETURNS INT
    LANGUAGE sql IMMUTABLE AS
$$
SELECT GREATEST(1, ceil(count(*) / 200.0))::INT
FROM jsonb_array_elements_text(body) AS paragraph,
     regexp_split_to_table(paragraph, '\s+') AS word
WHERE word <> ''
$$;

CREATE TABLE journal_post
(
    id           SERIAL PRIMARY KEY,
    title        TEXT        NOT NULL,
    slug         TEXT        NOT NULL UNIQUE,
    tag          TEXT        NOT NULL,
    published_on DATE        NOT NULL DEFAULT CURRENT_DATE,
    excerpt      TEXT        NOT NULL,
    body         JSONB       NOT NULL CHECK (jsonb_typeof(body) = 'array'),
    item_id      INT REFERENCES item (id) ON DELETE SET NULL,
    read_minutes INT         NOT NULL GENERATED ALWAYS AS (reading_minutes(body)) STORED,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    updated_at   TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX idx_journal_post_published_on ON journal_post (published_on DESC, id DESC);
CREATE INDEX idx_journal_post_item_id ON journal_post (item_id);

CREATE TRIGGER set_journal_post_timestamp
    BEFORE UPDATE
    ON journal_post
    FOR EACH ROW
EXECUTE FUNCTION trigger_set_timestamp();
