"""Counts words. It's "quick"."""
import re
from dataclasses import dataclass, field

WORD = re.compile(r"\b[\w']+\b")   # don't split "don't"

@dataclass
class Page:
    title: str
    lines: list[str] = field(default_factory=list)

    @property
    def words(self) -> int:
        return sum(len(WORD.findall(line)) for line in self.lines)

    async def report(self, width=40):
        '''Says how long the page is.'''
        text = f"{self.title!r:>{width}}: {self.words:,} words"
        names = f"{', '.join(f'<{n}>' for n in self.lines)}"
        big = f"""
        It's {"long" if self.words > 1_000 else 'short'}.
        """
        return text + names + big

if __name__ == "__main__":
    page = Page("Fire", ["Burns fast", 'It\'s light'])
    print(page.words, 0xFF, 3.14e-2, None)
