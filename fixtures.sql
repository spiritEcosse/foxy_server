DO
$$
    BEGIN

        -- Mock data for country
        INSERT INTO country (title, code)
        VALUES ('Country1', 'C1'),
               ('Country2', 'C2');

-- Mock data for shipping_profile
        INSERT INTO shipping_profile (title, country_id, postal_code, processing_time, shipping_upgrade_cost)
        VALUES ('Profile1', 1, '12345', 2, 10.00),
               ('Profile2', 2, '67890', 3, 15.00);

-- Mock data for item
        INSERT INTO item (title, meta_description, description, shipping_profile_id, price, slug, enabled, medium,
                          dimensions, year, sku, edition, orientation, artist_note, scripture_quote,
                          meta_title, focus_keyword)
        VALUES ('Item1', 'Meta1', 'Description1', 1, 100.00, 'item1', true, 'Oil on canvas', '36 × 48 in', 2024,
                'SKU-1', 'Original (1 of 1)', 'landscape', 'Artist note 1', 'The Lord''s verse 1',
                'Meta title 1', 'Focus 1'),
               ('Item2', 'Meta2', 'Description2', 2, 200.00, 'item2', false, '', '', NULL, '', '', 'portrait', '', '',
                '', '');

-- Mock data for user
        INSERT INTO "user" (email, password, first_name, last_name, birthday, has_newsletter)
        VALUES ('user1@example.com', 'password1', 'User', 'One', '2000-01-01', true),
               ('user2@example.com', 'password2', 'User', 'Two', '2000-02-02', false);

-- Mock data for address
        INSERT INTO "address" (address, country_id, city, zipcode, user_id)
        VALUES ('Address1', 1, 'City1', '12345', 1),
               ('Address2', 2, 'City2', '67890', 2);

-- Mock data for review
        INSERT INTO review (status, user_id, item_id, comment)
        VALUES ('Approved', 1, 1, 'Great product!'),
               ('Pending', 2, 2, 'Good quality.');

-- Mock data for media
        INSERT INTO media (src, item_id, sort, type, content_type, alt)
        VALUES ('media1.png', 1, 1, 'image', 'image/png', 'Alt 1'),
               ('media2.png', 2, 2, 'image', 'image/png', 'Alt 2'),
               ('media3.mp4', 1, 3, 'video', 'video/mp4', '');

-- Mock data for page
        INSERT INTO page (title, slug, meta_description, description, enabled, canonical_url)
        VALUES ('Page1', 'page1', 'Meta1', 'Description1', true, 'www.example.com/page1'),
               ('Page2', 'page2', 'Meta2', 'Description2', false, 'www.example.com/page2');

-- Mock data for shipping_rate
        INSERT INTO shipping_rate (shipping_profile_id, country_id, delivery_days_min, delivery_days_max)
        VALUES (1, 1, 1, 5),
               (2, 2, 2, 6),
               (1, NULL, 1, 5);

-- Mock data for basket
        INSERT INTO "basket" (user_id)
        VALUES (1),
               (2),
               (2),
               (2);

-- Mock data for basket_item
        INSERT INTO "basket_item" (item_id, quantity, basket_id, price)
        VALUES (1, 1, 1, 100.00),
               (2, 2, 2, 200.00);

-- Mock data for order
        INSERT INTO "order" (status, basket_id, total, total_ex_taxes, tax_rate, taxes, user_id, address_id, returned)
        VALUES ('Completed', 1, 100.00, 90.00, 0.10, 10.00, 1, 1, false),
               ('Processing', 2, 200.00, 180.00, 0.10, 20.00, 2, 2, false);

-- Mock data for financial_details
        INSERT INTO "financial_details" (tax_rate, gateway, gateway_merchant_id, merchant_id, merchant_name)
        VALUES (0.15, 'PayPal', 'merchant123', 'merchant001', 'Merchant One'),
               (0.10, 'Stripe', 'merchant456', 'merchant002', 'Merchant Two');

-- Mock data for collection
        INSERT INTO collection (title, slug, description, meta_description, enabled, tagline, theme_heading,
                                theme_body, scripture_quote, image, meta_title, focus_keyword)
        VALUES ('Collection1', 'collection1', 'Collection description 1', 'Collection meta 1', true, 'Tagline 1',
                'Theme heading 1', 'Theme body 1', 'The Lord''s quote 1', 'collections/image1.jpg',
                'Collection meta title 1', 'collection focus 1'),
               ('Collection2', 'collection2', 'Collection description 2', 'Collection meta 2', false, '', '', '', '',
                '', '', '');

-- Mock data for collection_item (item 1 appears in both collections)
        INSERT INTO collection_item (collection_id, item_id)
        VALUES (1, 1),
               (1, 2),
               (2, 1);
    END
$$;
