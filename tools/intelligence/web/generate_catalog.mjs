// One source of truth for website, native C++ and Studio inventory adapters.
import {writeFileSync} from 'node:fs';
import {products} from './products.mjs';
const [jsonPath,headerPath]=process.argv.slice(2);if(!jsonPath||!headerPath)throw Error('Usage: node generate_catalog.mjs catalog.json ProductCatalog.h');
writeFileSync(jsonPath,JSON.stringify({schema:'skell.intelligence.products.v1',availability:'development-inventory',products},null,2)+'\n',{flag:'wx'});
const q=x=>JSON.stringify(x);
const rows=products.map(p=>`    {${q(p.id)},${q(p.name)},${q(p.repository)},${q(p.tags.join('|'))}}`).join(',\n');
writeFileSync(headerPath,`#pragma once\n// Generated from tools/intelligence/web/products.mjs. Do not hand-edit.\n#include <array>\n#include <string_view>\nnamespace skellcore::intelligence {\nstruct ProductEntry {std::string_view id,name,repository,tags;};\ninline constexpr std::array<ProductEntry,${products.length}> productCatalog{{\n${rows}\n}};\n}\n`,{flag:'wx'});
