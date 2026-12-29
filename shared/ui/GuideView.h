#ifndef GUIDE_VIEW_H
#define GUIDE_VIEW_H


#include <Font.h>
#include <String.h>
#include <View.h>

#include <memory>
#include <vector>


class BBitmap;


// Lays out the small part of Markdown the user guide uses: headings, paragraphs,
// lists, notes ("> "), indented code and pictures, with bold, code and links.
class GuideView : public BView {
public:
								GuideView();
	virtual						~GuideView();

			// pictures are found relative to the guide's folder
			void				SetGuide(const BString& markdown, const char* folder);

			int32				CountSections() const;
			const char*			SectionName(int32 index) const;
			void				ShowSection(int32 index);
			// scrolls to the heading, of either level, with this text
			void				ShowHeading(const char* text);

	virtual	void				AttachedToWindow();
	virtual	void				FrameResized(float width, float height);
	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				KeyDown(const char* bytes, int32 numBytes);

private:
			enum Kind { TITLE, HEADING, SUBHEADING, PARAGRAPH, BULLET, NUMBER, NOTE, CODE,
				PICTURE };

			struct Block {
				Kind						kind;
				BString						text;
				BString						marker;
				std::shared_ptr<BBitmap>	picture;
				float						top = 0;
			};

			struct Run {
				BString			text;
				BString			link;
				BPoint			where;
				BFont			font;
				rgb_color		color;
				float			width;
			};

			struct Box {
				BRect			frame;
				rgb_color		color;
			};

			struct Picture {
				BRect			frame;
				BBitmap*		bitmap;
			};

			void				_Parse(const BString& markdown, const char* folder);
			void				_Layout();
			float				_Flow(const BString& text, const BFont& base,
									rgb_color color, float left, float right, float top);
			void				_UpdateScrollBar();
			const Run*			_LinkAt(BPoint where) const;

			std::vector<Block>	fBlocks;
			std::vector<Run>	fRuns;
			std::vector<Box>	fBoxes;
			std::vector<Picture> fPictures;
			float				fHeight = 0;
};


#endif
