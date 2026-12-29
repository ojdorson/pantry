#include "GuideView.h"

#include <Bitmap.h>
#include <Cursor.h>
#include <Path.h>
#include <ScrollBar.h>
#include <TranslationUtils.h>
#include <Url.h>
#include <Window.h>

#include <ctype.h>
#include <math.h>

#include <algorithm>


static const rgb_color kOrange = { 255, 138, 31, 255 };
static const rgb_color kTeal = { 0, 142, 151, 255 };


GuideView::GuideView()
	:
	BView("guide", B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE)
{
	SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
}


GuideView::~GuideView()
{
}


void
GuideView::SetGuide(const BString& markdown, const char* folder)
{
	_Parse(markdown, folder);
	_Layout();
}


int32
GuideView::CountSections() const
{
	return std::count_if(fBlocks.begin(), fBlocks.end(),
		[](const Block& block) { return block.kind == HEADING; });
}


const char*
GuideView::SectionName(int32 index) const
{
	for (const Block& block : fBlocks) {
		if (block.kind == HEADING && index-- == 0)
			return block.text.String();
	}
	return "";
}


void
GuideView::ShowSection(int32 index)
{
	for (const Block& block : fBlocks) {
		if (block.kind == HEADING && index-- == 0) {
			float last = std::max(0.0f, fHeight - Bounds().Height());
			ScrollTo(0, std::min(block.top, last));
			return;
		}
	}
}


void
GuideView::ShowHeading(const char* text)
{
	for (const Block& block : fBlocks) {
		if ((block.kind == HEADING || block.kind == SUBHEADING) && block.text == text) {
			float last = std::max(0.0f, fHeight - Bounds().Height());
			ScrollTo(0, std::min(block.top, last));
			return;
		}
	}
}


void
GuideView::AttachedToWindow()
{
	_Layout();
}


void
GuideView::FrameResized(float, float)
{
	_Layout();
	Invalidate();
}


void
GuideView::_Parse(const BString& markdown, const char* folder)
{
	fBlocks.clear();
	// lines that aren't blank or the start of something carry on the block before
	bool open = false;
	int32 start = 0;
	while (start < markdown.Length()) {
		int32 end = markdown.FindFirst('\n', start);
		if (end < 0)
			end = markdown.Length();
		BString line;
		markdown.CopyInto(line, start, end - start);
		start = end + 1;

		if (!open && line.StartsWith("    ")) {
			line.Remove(0, 4);
			if (!fBlocks.empty() && fBlocks.back().kind == CODE)
				fBlocks.back().text << "\n" << line;
			else
				fBlocks.push_back({ CODE, line });
			continue;
		}
		line.Trim();
		if (line.IsEmpty()) {
			open = false;
			continue;
		}

		int32 digits = 0;
		while (isdigit((uint8)line.ByteAt(digits)))
			digits++;

		Block block = { PARAGRAPH };
		int32 skip = 0;
		if (line.StartsWith("### ")) {
			block.kind = SUBHEADING;
			skip = 4;
		} else if (line.StartsWith("## ")) {
			block.kind = HEADING;
			skip = 3;
		} else if (line.StartsWith("# ")) {
			block.kind = TITLE;
			skip = 2;
		} else if (line.StartsWith("- ")) {
			block.kind = BULLET;
			block.marker = B_UTF8_BULLET;
			skip = 2;
		} else if (digits > 0 && line.ByteAt(digits) == '.') {
			block.kind = NUMBER;
			line.CopyInto(block.marker, 0, digits + 1);
			skip = digits + 2;
		} else if (line.StartsWith("> ")) {
			block.kind = NOTE;
			skip = 2;
		} else if (line.StartsWith("![")) {
			block.kind = PICTURE;
			int32 from = line.FindFirst("](");
			int32 to = line.FindLast(')');
			if (from < 0 || to < from)
				continue;
			BString name;
			line.CopyInto(name, from + 2, to - from - 2);
			BPath path(folder, name.String());
			block.picture.reset(BTranslationUtils::GetBitmapFile(path.Path()));
			if (block.picture != NULL)
				fBlocks.push_back(block);
			open = false;
			continue;
		} else if (open) {
			fBlocks.back().text << " " << line;
			continue;
		}
		line.Remove(0, skip);
		block.text = line;
		fBlocks.push_back(block);
		open = block.kind >= PARAGRAPH;
	}
}


// Places the words of a piece of text between two edges, and returns where the next
// thing can start.
float
GuideView::_Flow(const BString& text, const BFont& base, rgb_color color, float left,
	float right, float top)
{
	font_height metrics;
	base.GetHeight(&metrics);
	float step = ceilf((metrics.ascent + metrics.descent + metrics.leading) * 1.2);
	float baseline = top + ceilf(metrics.ascent);
	float space = base.StringWidth(" ");

	bool bold = false, code = false, gap = false;
	BString link, word;
	float x = left;
	size_t glued = fRuns.size();

	auto place = [&]() {
		if (word.IsEmpty())
			return;
		BFont font(code ? *be_fixed_font : bold ? *be_bold_font : base);
		font.SetSize(base.Size());
		Run run = { word, link, BPoint(), font,
			link.IsEmpty() ? color : kTeal, font.StringWidth(word.String()) };
		if (gap && x > left)
			x += space;
		if (gap)
			glued = fRuns.size();
		if (x + run.width > right && x > left) {
			// punctuation stays with the word it follows, even in another style
			float shift = glued < fRuns.size() ? fRuns[glued].where.x - left : x - left;
			if (glued < fRuns.size() && fRuns[glued].where.x <= left)
				shift = x - left;
			baseline += step;
			for (size_t i = glued; shift < x - left && i < fRuns.size(); i++)
				fRuns[i].where += BPoint(-shift, step);
			x -= shift;
		}
		run.where.Set(x, baseline);
		x += run.width;
		fRuns.push_back(run);
		word = "";
		gap = false;
	};

	for (int32 i = 0; i < text.Length(); i++) {
		char c = text[i];
		if (c == ' ') {
			place();
			gap = true;
		} else if (c == '`') {
			place();
			code = !code;
		} else if (c == '*' && text.ByteAt(i + 1) == '*') {
			place();
			bold = !bold;
			i++;
		} else if (c == '[') {
			int32 middle = text.FindFirst("](", i);
			int32 close = middle < 0 ? -1 : text.FindFirst(')', middle);
			if (close < 0) {
				word << c;
				continue;
			}
			place();
			text.CopyInto(link, middle + 2, close - middle - 2);
			for (int32 j = i + 1; j < middle; j++) {
				if (text[j] == ' ') {
					place();
					gap = true;
				} else
					word << text[j];
			}
			place();
			link = "";
			i = close;
		} else
			word << c;
	}
	place();
	return baseline - ceilf(metrics.ascent) + step;
}


void
GuideView::_Layout()
{
	fRuns.clear();
	fBoxes.clear();
	fPictures.clear();

	const float em = be_plain_font->Size();
	const float margin = em * 1.8;
	const float width = std::max(Bounds().Width() - 2 * margin, em * 15);
	// long lines are tiring to read
	const float right = margin + std::min(width, em * 50);
	const rgb_color ink = ui_color(B_DOCUMENT_TEXT_COLOR);
	const rgb_color paper = ui_color(B_DOCUMENT_BACKGROUND_COLOR);

	BFont body(be_plain_font);
	BFont title(be_bold_font);
	title.SetSize(em * 2);
	BFont heading(be_bold_font);
	heading.SetSize(em * 1.45);
	BFont subheading(be_bold_font);
	subheading.SetSize(em * 1.1);

	float y = margin;
	for (size_t i = 0; i < fBlocks.size(); i++) {
		Block& block = fBlocks[i];
		switch (block.kind) {
			case TITLE:
				y = _Flow(block.text, title, ink, margin, right, y);
				fBoxes.push_back({ BRect(margin, y + 2, margin + em * 8, y + 5), kOrange });
				y += em * 1.4;
				break;

			case HEADING:
				y += em;
				block.top = y - em;
				y = _Flow(block.text, heading, ink, margin, right, y);
				fBoxes.push_back({ BRect(margin, y + 1, right, y + 2), kOrange });
				y += em;
				break;

			case SUBHEADING:
				y += em * 0.4;
				y = _Flow(block.text, subheading, kTeal, margin, right, y) + em * 0.3;
				break;

			case PARAGRAPH:
				y = _Flow(block.text, body, ink, margin, right, y) + em * 0.8;
				break;

			case BULLET:
			case NUMBER:
			{
				float indent = margin + em * 1.8;
				font_height metrics;
				be_bold_font->GetHeight(&metrics);
				fRuns.push_back({ block.marker, "",
					BPoint(margin + em * 0.4, y + ceilf(metrics.ascent)), *be_bold_font, kTeal,
					be_bold_font->StringWidth(block.marker.String()) });
				y = _Flow(block.text, body, ink, indent, right, y) + em * 0.25;
				if (i + 1 >= fBlocks.size() || fBlocks[i + 1].kind != block.kind)
					y += em * 0.6;
				break;
			}

			case NOTE:
			{
				size_t back = fBoxes.size();
				fBoxes.push_back({ BRect(), mix_color(paper, kTeal, 28) });
				float bottom = _Flow(block.text, body, ink, margin + em * 1.2, right - em,
					y + em * 0.6) + em * 0.4;
				fBoxes[back].frame.Set(margin, y, right, bottom);
				fBoxes.push_back({ BRect(margin, y, margin + 3, bottom), kTeal });
				y = bottom + em;
				break;
			}

			case CODE:
			{
				font_height metrics;
				be_fixed_font->GetHeight(&metrics);
				float step = ceilf(metrics.ascent + metrics.descent + metrics.leading) + 2;
				size_t back = fBoxes.size();
				fBoxes.push_back({ BRect(), mix_color(paper, ink, 16) });
				float line = y + em * 0.6;
				int32 start = 0;
				while (start <= block.text.Length()) {
					int32 end = block.text.FindFirst('\n', start);
					if (end < 0)
						end = block.text.Length();
					BString text;
					block.text.CopyInto(text, start, end - start);
					fRuns.push_back({ text, "", BPoint(margin + em, line + ceilf(metrics.ascent)),
						*be_fixed_font, ink, be_fixed_font->StringWidth(text.String()) });
					line += step;
					start = end + 1;
				}
				fBoxes[back].frame.Set(margin, y, right, line + em * 0.6);
				y = line + em * 1.6;
				break;
			}

			case PICTURE:
			{
				BRect bounds = block.picture->Bounds();
				float scale = std::min(1.0f, (right - margin) / (bounds.Width() + 1));
				BRect frame(margin, y, margin + floorf((bounds.Width() + 1) * scale) - 1,
					y + floorf((bounds.Height() + 1) * scale) - 1);
				fPictures.push_back({ frame, block.picture.get() });
				y = frame.bottom + em * 1.4;
				break;
			}
		}
	}
	fHeight = y + margin;
	_UpdateScrollBar();
}


void
GuideView::_UpdateScrollBar()
{
	BScrollBar* bar = ScrollBar(B_VERTICAL);
	if (bar == NULL)
		return;
	float visible = Bounds().Height();
	bar->SetRange(0, std::max(0.0f, fHeight - visible));
	bar->SetProportion(std::min(1.0f, visible / std::max(fHeight, 1.0f)));
	bar->SetSteps(be_plain_font->Size() * 2, visible * 0.9);
}


void
GuideView::Draw(BRect updateRect)
{
	for (const Box& box : fBoxes) {
		if (box.frame.Intersects(updateRect)) {
			SetHighColor(box.color);
			FillRect(box.frame);
		}
	}
	for (const Picture& picture : fPictures) {
		if (!picture.frame.Intersects(updateRect))
			continue;
		DrawBitmap(picture.bitmap, picture.bitmap->Bounds(), picture.frame,
			B_FILTER_BITMAP_BILINEAR);
		SetHighColor(kTeal);
		StrokeRect(picture.frame.InsetByCopy(-1, -1));
	}
	SetDrawingMode(B_OP_OVER);
	for (const Run& run : fRuns) {
		if (run.where.y < updateRect.top - 40 || run.where.y > updateRect.bottom + 40)
			continue;
		SetFont(&run.font);
		SetHighColor(run.color);
		DrawString(run.text.String(), run.where);
		if (!run.link.IsEmpty())
			StrokeLine(run.where + BPoint(0, 2), run.where + BPoint(run.width, 2));
	}
	SetDrawingMode(B_OP_COPY);
}


const GuideView::Run*
GuideView::_LinkAt(BPoint where) const
{
	for (const Run& run : fRuns) {
		BRect frame(run.where.x, run.where.y - run.font.Size(), run.where.x + run.width,
			run.where.y + 3);
		if (!run.link.IsEmpty() && frame.Contains(where))
			return &run;
	}
	return NULL;
}


void
GuideView::MouseDown(BPoint where)
{
	MakeFocus();
	const Run* run = _LinkAt(where);
	if (run != NULL)
		BUrl(run->link.String(), false).OpenWithPreferredApplication();
}


void
GuideView::MouseMoved(BPoint where, uint32 transit, const BMessage*)
{
	BCursor cursor(transit != B_EXITED_VIEW && _LinkAt(where) != NULL
		? B_CURSOR_ID_FOLLOW_LINK : B_CURSOR_ID_SYSTEM_DEFAULT);
	SetViewCursor(&cursor);
}


void
GuideView::KeyDown(const char* bytes, int32 numBytes)
{
	float page = Bounds().Height() * 0.9;
	float line = be_plain_font->Size() * 2;
	float to = Bounds().top;
	switch (bytes[0]) {
		case B_UP_ARROW:
			to -= line;
			break;
		case B_DOWN_ARROW:
			to += line;
			break;
		case B_PAGE_UP:
			to -= page;
			break;
		case B_PAGE_DOWN:
		case B_SPACE:
			to += page;
			break;
		case B_HOME:
			to = 0;
			break;
		case B_END:
			to = fHeight;
			break;
		default:
			BView::KeyDown(bytes, numBytes);
			return;
	}
	ScrollTo(0, std::max(0.0f, std::min(to, fHeight - Bounds().Height())));
}
